/**
 * @file power_saving_algorithms.hpp
 * @brief 5G gNodeB Power Saving System - Power Saving Algorithms
 * 
 * Implements various power saving algorithms including:
 * - Micro-sleep control
 * - Cell dormancy
 * - Carrier shutdown
 * - Symbol-level shutdown
 * - AI-based predictive power management
 * 
 * @author 5G Power Management Team
 * @version 1.0.0
 */

#ifndef POWER_SAVING_ALGORITHMS_HPP
#define POWER_SAVING_ALGORITHMS_HPP

#include "gnodeb_types.hpp"
#include "power_state_machine.hpp"
#include <deque>
#include <random>
#include <cmath>

namespace gnodeb {

// =============================================================================
// Algorithm Base Class
// =============================================================================

/**
 * @brief Abstract base class for power saving algorithms
 */
class PowerSavingAlgorithm {
public:
    virtual ~PowerSavingAlgorithm() = default;
    
    /**
     * @brief Evaluate current conditions and propose power saving actions
     * @param status Current gNodeB status
     * @param metrics Current power metrics
     * @return List of proposed actions
     */
    virtual std::vector<PowerSavingAction> evaluate(
        const GNodeBStatus& status,
        const PowerMetrics& metrics) = 0;
    
    /**
     * @brief Get algorithm name
     */
    virtual std::string getName() const = 0;
    
    /**
     * @brief Get estimated power savings from this algorithm
     */
    virtual PowerWatts getEstimatedSavings() const = 0;
    
    /**
     * @brief Check if algorithm is applicable in current state
     */
    virtual bool isApplicable(const GNodeBStatus& status) const = 0;
    
    /**
     * @brief Enable/disable the algorithm
     */
    void setEnabled(bool enabled) { enabled_ = enabled; }
    bool isEnabled() const { return enabled_; }
    
protected:
    bool enabled_ = true;
};

// =============================================================================
// Micro-Sleep Algorithm
// =============================================================================

/**
 * @brief Micro-sleep power saving algorithm
 * 
 * Implements fine-grained sleep control during low-activity periods
 * at subframe/symbol level granularity.
 */
class MicroSleepAlgorithm : public PowerSavingAlgorithm {
public:
    struct Config {
        bool enabled = true;
        TimeMs min_sleep_duration = 10;         // 10 microseconds minimum
        TimeMs max_sleep_duration = 100000;     // 100 ms maximum
        Percentage activation_threshold = 30;   // Activate below 30% load
        Percentage deactivation_threshold = 50; // Deactivate above 50% load
        uint32_t observation_window_ms = 100;   // Observation window
        uint32_t min_consecutive_low_load = 3;  // Consecutive low-load periods
    };
    
    explicit MicroSleepAlgorithm(const Config& config = Config());
    
    std::vector<PowerSavingAction> evaluate(
        const GNodeBStatus& status,
        const PowerMetrics& metrics) override;
    
    std::string getName() const override { return "MicroSleepAlgorithm"; }
    PowerWatts getEstimatedSavings() const override;
    bool isApplicable(const GNodeBStatus& status) const override;
    
    void updateLoadHistory(Percentage load);
    bool shouldEnterMicroSleep() const;
    bool shouldExitMicroSleep() const;
    TimeMs calculateOptimalSleepDuration() const;
    
    void setConfig(const Config& config) { config_ = config; }
    const Config& getConfig() const { return config_; }
    
private:
    Config config_;
    std::deque<Percentage> load_history_;
    PowerWatts estimated_savings_;
    bool in_micro_sleep_;
    TimeMs total_sleep_time_;
    
    static constexpr PowerWatts BASE_POWER_SAVING = 50.0;  // Watts saved per micro-sleep
};

// =============================================================================
// Cell Dormancy Algorithm
// =============================================================================

/**
 * @brief Cell dormancy power saving algorithm
 * 
 * Manages individual cell dormancy states based on traffic load,
 * allowing cells to enter low-power modes during low-traffic periods.
 */
class CellDormancyAlgorithm : public PowerSavingAlgorithm {
public:
    struct Config {
        bool enabled = true;
        Percentage activation_threshold = 20;   // Activate below 20% load
        Percentage deactivation_threshold = 35; // Deactivate above 35% load
        TimeSeconds min_dormancy_duration = 60; // Minimum dormancy time
        TimeSeconds max_dormancy_duration = 3600; // Maximum dormancy (1 hour)
        uint32_t wakeup_advance_ms = 100;       // Advance wakeup time
        bool allowEmergencyWakeup = true;       // Allow immediate wakeup for emergency
    };
    
    explicit CellDormancyAlgorithm(const Config& config = Config());
    
    std::vector<PowerSavingAction> evaluate(
        const GNodeBStatus& status,
        const PowerMetrics& metrics) override;
    
    std::string getName() const override { return "CellDormancyAlgorithm"; }
    PowerWatts getEstimatedSavings() const override;
    bool isApplicable(const GNodeBStatus& status) const override;
    
    /**
     * @brief Check if a specific cell should go dormant
     */
    bool shouldCellGoDormant(CellId cell_id, const PowerMetrics& metrics) const;
    
    /**
     * @brief Check if a dormant cell should wake up
     */
    bool shouldCellWakeUp(CellId cell_id, const PowerMetrics& metrics) const;
    
    /**
     * @brief Get dormant cells list
     */
    std::vector<CellId> getDormantCells() const;
    
    void setConfig(const Config& config) { config_ = config; }
    const Config& getConfig() const { return config_; }

private:
    Config config_;
    std::map<CellId, std::chrono::system_clock::time_point> dormant_cells_;
    std::map<CellId, PowerWatts> cell_power_savings_;
    PowerWatts total_estimated_savings_;
    
    PowerWatts calculateCellPowerSaving(const CellConfig& cell) const;
};

// =============================================================================
// Carrier Shutdown Algorithm
// =============================================================================

/**
 * @brief Carrier shutdown power saving algorithm
 * 
 * Manages carrier component shutdowns for cells with carrier aggregation,
 * allowing secondary carriers to be shutdown during low-traffic periods.
 */
class CarrierShutdownAlgorithm : public PowerSavingAlgorithm {
public:
    struct Config {
        bool enabled = true;
        Percentage activation_threshold = 15;     // Activate below 15% load
        Percentage deactivation_threshold = 25;   // Deactivate above 25% load
        TimeSeconds activation_delay = 300;       // 5 minutes delay before shutdown
        TimeSeconds deactivation_delay = 10;      // 10 seconds to reactivate
        uint8_t min_active_carriers = 1;          // Keep at least 1 carrier active
        bool prioritize_primary_carrier = true;   // Always keep primary carrier
    };
    
    explicit CarrierShutdownAlgorithm(const Config& config = Config());
    
    std::vector<PowerSavingAction> evaluate(
        const GNodeBStatus& status,
        const PowerMetrics& metrics) override;
    
    std::string getName() const override { return "CarrierShutdownAlgorithm"; }
    PowerWatts getEstimatedSavings() const override;
    bool isApplicable(const GNodeBStatus& status) const override;
    
    std::vector<CarrierId> getShutdownCarriers() const;
    bool canShutdownCarrier(CarrierId carrier_id, const GNodeBStatus& status) const;
    
    void setConfig(const Config& config) { config_ = config; }
    const Config& getConfig() const { return config_; }

private:
    Config config_;
    std::map<CarrierId, std::chrono::system_clock::time_point> shutdown_carriers_;
    std::map<CarrierId, std::chrono::system_clock::time_point> pending_shutdown_;
    PowerWatts total_estimated_savings_;
    
    PowerWatts calculateCarrierPowerSaving(const CarrierConfig& carrier) const;
};

// =============================================================================
// Symbol Shutdown Algorithm
// =============================================================================

/**
 * @brief Symbol-level shutdown algorithm
 * 
 * Implements fine-grained symbol-level power control for downlink
 * transmission, shutting down unused symbols to save power.
 */
class SymbolShutdownAlgorithm : public PowerSavingAlgorithm {
public:
    struct Config {
        bool enabled = true;
        uint8_t max_symbols_shutdown = 6;      // Maximum symbols to shutdown
        Percentage activation_threshold = 40;   // Activate below 40% load
        bool preserve_ssb_symbols = true;       // Keep SSB symbols active
        bool preserve_pdcch_symbols = true;     // Keep PDCCH symbols active
        bool adaptive_symbol_selection = true;  // Use adaptive selection
    };
    
    explicit SymbolShutdownAlgorithm(const Config& config = Config());
    
    std::vector<PowerSavingAction> evaluate(
        const GNodeBStatus& status,
        const PowerMetrics& metrics) override;
    
    std::string getName() const override { return "SymbolShutdownAlgorithm"; }
    PowerWatts getEstimatedSavings() const override;
    bool isApplicable(const GNodeBStatus& status) const override;
    
    /**
     * @brief Calculate which symbols can be shutdown
     */
    std::vector<uint8_t> calculateShutdownSymbols(
        const GNodeBStatus& status,
        uint8_t num_symbols_to_shutdown) const;
    
    void setConfig(const Config& config) { config_ = config; }
    const Config& getConfig() const { return config_; }

private:
    Config config_;
    std::vector<uint8_t> current_shutdown_symbols_;
    PowerWatts total_estimated_savings_;
    
    static constexpr double SYMBOL_POWER_FRACTION = 0.015;  // ~1.5% per symbol
};

// =============================================================================
// Deep Sleep Algorithm
// =============================================================================

/**
 * @brief Deep sleep power saving algorithm
 * 
 * Manages deep sleep state for extended periods of inactivity,
 * providing maximum power savings but with longer wake-up times.
 */
class DeepSleepAlgorithm : public PowerSavingAlgorithm {
public:
    struct Config {
        bool enabled = true;
        Percentage activation_threshold = 5;      // Activate below 5% load
        Percentage deactivation_threshold = 10;   // Deactivate above 10% load
        TimeSeconds min_sleep_duration = 1800;    // 30 minutes minimum
        TimeSeconds max_sleep_duration = 28800;   // 8 hours maximum
        TimeSeconds wakeup_time = 60;             // 60 seconds to wake up
        bool require_schedule_approval = true;    // Require schedule approval
        bool allowEmergencyWakeup = true;
    };
    
    explicit DeepSleepAlgorithm(const Config& config = Config());
    
    std::vector<PowerSavingAction> evaluate(
        const GNodeBStatus& status,
        const PowerMetrics& metrics) override;
    
    std::string getName() const override { return "DeepSleepAlgorithm"; }
    PowerWatts getEstimatedSavings() const override;
    bool isApplicable(const GNodeBStatus& status) const override;
    
    bool shouldEnterDeepSleep(const PowerMetrics& metrics) const;
    bool shouldExitDeepSleep(const PowerMetrics& metrics) const;
    
    void setConfig(const Config& config) { config_ = config; }
    const Config& getConfig() const { return config_; }

private:
    Config config_;
    bool in_deep_sleep_;
    std::chrono::system_clock::time_point sleep_start_time_;
    PowerWatts total_estimated_savings_;
};

// =============================================================================
// AI-Based Predictive Power Management
// =============================================================================

/**
 * @brief Simple neural network layer for prediction
 */
struct NeuralLayer {
    std::vector<std::vector<double>> weights;
    std::vector<double> biases;
    
    std::vector<double> forward(const std::vector<double>& input) const;
    static double relu(double x) { return std::max(0.0, x); }
    static double sigmoid(double x) { return 1.0 / (1.0 + std::exp(-x)); }
};

/**
 * @brief AI-based predictive power management algorithm
 * 
 * Uses machine learning techniques to predict traffic patterns
 * and proactively manage power states.
 */
class PredictivePowerAlgorithm : public PowerSavingAlgorithm {
public:
    struct Config {
        bool enabled = true;
        uint32_t prediction_window_seconds = 3600;  // 1 hour prediction
        uint32_t training_interval_seconds = 300;   // 5 minutes
        double confidence_threshold = 0.7;          // 70% confidence
        bool use_historical_data = true;
        bool use_time_features = true;
        bool adaptive_learning = true;
        double learning_rate = 0.01;
    };
    
    struct TrafficFeatures {
        double load_factor;
        uint8_t hour_of_day;
        uint8_t day_of_week;
        double historical_avg_load;
        double trend_direction;       // -1 to +1
        double variability;           // Standard deviation
    };
    
    explicit PredictivePowerAlgorithm(const Config& config = Config());
    
    std::vector<PowerSavingAction> evaluate(
        const GNodeBStatus& status,
        const PowerMetrics& metrics) override;
    
    std::string getName() const override { return "PredictivePowerAlgorithm"; }
    PowerWatts getEstimatedSavings() const override;
    bool isApplicable(const GNodeBStatus& status) const override;
    
    /**
     * @brief Predict load for future time window
     */
    double predictLoad(const TrafficFeatures& features) const;
    
    /**
     * @brief Update model with new data
     */
    void train(const TrafficFeatures& features, double actual_load);
    
    /**
     * @brief Get prediction confidence
     */
    double getConfidence() const { return last_confidence_; }
    
    /**
     * @brief Add traffic pattern to history
     */
    void addTrafficPattern(const TrafficPattern& pattern);
    
    void setConfig(const Config& config) { config_ = config; }
    const Config& getConfig() const { return config_; }

private:
    Config config_;
    
    // Simple neural network for prediction
    NeuralLayer hidden_layer_;
    NeuralLayer output_layer_;
    
    // Traffic history
    std::deque<TrafficPattern> traffic_history_;
    static constexpr size_t MAX_HISTORY_SIZE = 10000;
    
    // Model state
    double last_confidence_;
    double last_prediction_;
    PowerWatts total_estimated_savings_;
    
    void initializeModel();
    TrafficFeatures extractFeatures(const GNodeBStatus& status) const;
    double calculateHistoricalAverage(uint8_t hour, uint8_t day) const;
    double calculateTrend() const;
    double calculateVariability() const;
};

// =============================================================================
// Power Saving Algorithm Manager
// =============================================================================

/**
 * @brief Manages multiple power saving algorithms
 * 
 * Coordinates between different algorithms, resolves conflicts,
 * and ensures coherent power saving strategy.
 */
class PowerSavingAlgorithmManager {
public:
    /**
     * @brief Algorithm priority levels
     */
    enum class Priority : uint8_t {
        LOW = 0,
        NORMAL = 1,
        HIGH = 2,
        CRITICAL = 3
    };
    
    struct AlgorithmInfo {
        std::shared_ptr<PowerSavingAlgorithm> algorithm;
        Priority priority;
        bool enabled;
    };
    
    PowerSavingAlgorithmManager();
    ~PowerSavingAlgorithmManager() = default;
    
    /**
     * @brief Register an algorithm
     */
    void registerAlgorithm(
        std::shared_ptr<PowerSavingAlgorithm> algorithm,
        Priority priority = Priority::NORMAL);
    
    /**
     * @brief Unregister an algorithm
     */
    void unregisterAlgorithm(const std::string& name);
    
    /**
     * @brief Evaluate all algorithms and get combined actions
     */
    std::vector<PowerSavingAction> evaluateAll(
        const GNodeBStatus& status,
        const PowerMetrics& metrics);
    
    /**
     * @brief Resolve conflicts between proposed actions
     */
    std::vector<PowerSavingAction> resolveConflicts(
        std::vector<PowerSavingAction>& actions);
    
    /**
     * @brief Get total estimated savings from all algorithms
     */
    PowerWatts getTotalEstimatedSavings() const;
    
    /**
     * @brief Enable/disable specific algorithm
     */
    void setAlgorithmEnabled(const std::string& name, bool enabled);
    
    /**
     * @brief Get algorithm by name
     */
    std::shared_ptr<PowerSavingAlgorithm> getAlgorithm(const std::string& name) const;
    
    /**
     * @brief Get all registered algorithms
     */
    std::vector<AlgorithmInfo> getAllAlgorithms() const;

private:
    std::map<std::string, AlgorithmInfo> algorithms_;
    mutable std::mutex mutex_;
    
    bool actionsConflict(const PowerSavingAction& a, const PowerSavingAction& b) const;
    PowerSavingAction selectBetterAction(
        const PowerSavingAction& a,
        const PowerSavingAction& b) const;
};

} // namespace gnodeb

#endif // POWER_SAVING_ALGORITHMS_HPP
