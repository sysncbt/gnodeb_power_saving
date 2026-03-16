/**
 * @file gnodeb_power_manager.hpp
 * @brief 5G gNodeB Power Saving System - Main Power Manager
 * 
 * Central coordinator for all power saving functionality,
 * managing state transitions, algorithm execution, and monitoring.
 * 
 * @author 5G Power Management Team
 * @version 1.0.0
 */

#ifndef GNODEB_POWER_MANAGER_HPP
#define GNODEB_POWER_MANAGER_HPP

#include "gnodeb_types.hpp"
#include "power_state_machine.hpp"
#include "power_saving_algorithms.hpp"
#include "power_monitor.hpp"
#include <memory>
#include <thread>
#include <atomic>

namespace gnodeb {

/**
 * @brief Main Power Manager for gNodeB
 * 
 * Coordinates all power saving components:
 * - State machine management
 * - Algorithm execution
 * - Power monitoring
 * - Traffic analysis
 * - Configuration management
 */
class GNodeBPowerManager {
public:
    /**
     * @brief Manager configuration
     */
    struct Config {
        std::string gnb_id;
        std::string site_name;
        double latitude;
        double longitude;
        
        // Timing parameters
        TimeMs evaluation_interval_ms = 1000;      // 1 second evaluation
        TimeMs metrics_interval_ms = 100;          // 100 ms metrics
        TimeMs reporting_interval_ms = 60000;      // 1 minute reporting
        
        // Control parameters
        bool auto_power_saving = true;             // Enable automatic power saving
        bool require_confirmation = false;         // Require confirmation for critical actions
        bool enable_logging = true;
        std::string log_path = "/var/log/gnodeb/power_manager.log";
        
        // Safety parameters
        TimeSeconds min_state_hold_time = 30;      // Minimum time in any state
        Percentage emergency_wakeup_threshold = 80; // Immediate wakeup above 80% load
    };
    
    /**
     * @brief Manager status
     */
    struct ManagerStatus {
        bool initialized;
        bool running;
        PowerState current_state;
        PowerWatts current_power;
        PowerWatts baseline_power;
        PowerWatts saved_power;
        double energy_savings_percent;
        uint32_t active_algorithms;
        std::chrono::system_clock::time_point uptime;
        std::string last_action;
        std::string last_error;
    };
    
    /**
     * @brief Event types for callbacks
     */
    enum class EventType : uint8_t {
        STATE_CHANGE,
        POWER_SAVING_ACTIVATED,
        POWER_SAVING_DEACTIVATED,
        ALERT_RAISED,
        CONFIG_CHANGED,
        ERROR_OCCURRED
    };
    
    /**
     * @brief Event structure
     */
    struct Event {
        EventType type;
        std::chrono::system_clock::time_point timestamp;
        std::string description;
        std::map<std::string, std::string> details;
    };
    
    using EventCallback = std::function<void(const Event&)>;
    
    /**
     * @brief Constructor
     */
    explicit GNodeBPowerManager(const Config& config = Config());
    
    /**
     * @brief Destructor
     */
    ~GNodeBPowerManager();
    
    // =========================================================================
    // Lifecycle Management
    // =========================================================================
    
    /**
     * @brief Initialize the power manager
     * @return true if successful
     */
    bool initialize();
    
    /**
     * @brief Start power management
     * @return true if successful
     */
    bool start();
    
    /**
     * @brief Stop power management
     */
    void stop();
    
    /**
     * @brief Shutdown the manager gracefully
     */
    void shutdown();
    
    /**
     * @brief Check if manager is running
     */
    bool isRunning() const { return running_; }
    
    /**
     * @brief Check if manager is initialized
     */
    bool isInitialized() const { return initialized_; }
    
    // =========================================================================
    // Configuration Management
    // =========================================================================
    
    /**
     * @brief Set power saving configuration
     */
    void setPowerSavingConfig(const PowerSavingConfig& config);
    
    /**
     * @brief Get power saving configuration
     */
    PowerSavingConfig getPowerSavingConfig() const;
    
    /**
     * @brief Load configuration from file
     */
    bool loadConfig(const std::string& filepath);
    
    /**
     * @brief Save configuration to file
     */
    bool saveConfig(const std::string& filepath) const;
    
    /**
     * @brief Set cell configuration
     */
    void setCellConfig(const std::vector<CellConfig>& cells);
    
    /**
     * @brief Set carrier configuration
     */
    void setCarrierConfig(const std::vector<CarrierConfig>& carriers);
    
    // =========================================================================
    // Status and Metrics
    // =========================================================================
    
    /**
     * @brief Get manager status
     */
    ManagerStatus getStatus() const;
    
    /**
     * @brief Get current power metrics
     */
    PowerMetrics getPowerMetrics() const;
    
    /**
     * @brief Get gNodeB status
     */
    GNodeBStatus getGNodeBStatus() const;
    
    /**
     * @brief Get historical metrics
     */
    std::vector<PowerMetrics> getHistoricalMetrics(
        std::chrono::system_clock::time_point start,
        std::chrono::system_clock::time_point end) const;
    
    /**
     * @brief Get power saving statistics
     */
    struct PowerSavingStats {
        double total_energy_saved_kwh;
        double average_power_reduction_w;
        Percentage average_power_reduction_percent;
        TimeMs total_sleep_time_ms;
        uint32_t sleep_transitions;
        std::map<PowerState, TimeMs> time_per_state;
        std::map<std::string, double> savings_per_algorithm;
    };
    PowerSavingStats getPowerSavingStats() const;
    
    // =========================================================================
    // Manual Control
    // =========================================================================
    
    /**
     * @brief Request specific power state
     */
    TransitionResult requestPowerState(PowerState state, const std::string& reason = "");
    
    /**
     * @brief Enable/disable power saving
     */
    void setPowerSavingEnabled(bool enabled);
    
    /**
     * @brief Enable/disable specific algorithm
     */
    void setAlgorithmEnabled(const std::string& algorithm_name, bool enabled);
    
    /**
     * @brief Force immediate wakeup
     */
    void forceWakeup(const std::string& reason);
    
    /**
     * @brief Execute specific power saving action
     */
    bool executeAction(const PowerSavingAction& action);
    
    // =========================================================================
    // Event Handling
    // =========================================================================
    
    /**
     * @brief Register event callback
     */
    void registerEventCallback(EventCallback callback);
    
    /**
     * @brief Notify traffic update
     */
    void notifyTrafficUpdate(
        uint32_t active_ues,
        double dl_throughput_mbps,
        double ul_throughput_mbps,
        uint32_t prb_used,
        uint32_t prb_total);
    
    // =========================================================================
    // Diagnostic Functions
    // =========================================================================
    
    /**
     * @brief Run diagnostic check
     */
    struct DiagnosticResult {
        bool passed;
        std::vector<std::string> warnings;
        std::vector<std::string> errors;
        std::map<std::string, double> metrics;
    };
    DiagnosticResult runDiagnostics();
    
    /**
     * @brief Export all data for analysis
     */
    bool exportData(const std::string& directory) const;
    
    /**
     * @brief Get debug information
     */
    std::string getDebugInfo() const;

private:
    // Configuration
    Config config_;
    PowerSavingConfig power_saving_config_;
    GNodeBStatus gnb_status_;
    
    // Components
    std::unique_ptr<PowerStateMachine> state_machine_;
    std::unique_ptr<PowerSavingAlgorithmManager> algorithm_manager_;
    std::unique_ptr<PowerMonitor> power_monitor_;
    std::unique_ptr<TrafficMonitor> traffic_monitor_;
    
    // State
    std::atomic<bool> initialized_;
    std::atomic<bool> running_;
    std::thread main_thread_;
    std::thread metrics_thread_;
    
    // Metrics history
    mutable std::mutex metrics_mutex_;
    std::deque<PowerMetrics> metrics_history_;
    static constexpr size_t MAX_METRICS_HISTORY = 86400;  // 24 hours at 1s
    
    // Power saving statistics
    PowerSavingStats power_saving_stats_;
    
    // Event handling
    std::vector<EventCallback> event_callbacks_;
    ThreadSafeQueue<Event> event_queue_;
    std::thread event_thread_;
    
    // Baseline power (for comparison)
    PowerWatts baseline_power_;
    
    // Logging
    std::ofstream log_file_;
    
    // Main thread function
    void mainLoop();
    void metricsLoop();
    void eventLoop();
    
    // Helper functions
    void evaluatePowerSaving();
    void executeActions(const std::vector<PowerSavingAction>& actions);
    void updateMetrics();
    void generateReport();
    void emitEvent(const Event& event);
    void log(const std::string& message);
    
    // State machine callbacks
    void onStateEnter(PowerState state, const TransitionContext& context);
    void onStateExit(PowerState state, const TransitionContext& context);
    
    // Algorithm setup
    void initializeAlgorithms();
    
    // Utility functions
    PowerWatts calculateBaselinePower() const;
    bool shouldEmergencyWakeup() const;
    void handleEmergencyWakeup();
};

} // namespace gnodeb

#endif // GNODEB_POWER_MANAGER_HPP
