/**
 * @file gnodeb_types.hpp
 * @brief 5G gNodeB Power Saving System - Core Type Definitions
 * 
 * This file defines the fundamental data types, structures, and enumerations
 * used throughout the gNodeB power saving software system.
 * 
 * @author 5G Power Management Team
 * @version 1.0.0
 */

#ifndef GNODEB_TYPES_HPP
#define GNODEB_TYPES_HPP

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <memory>
#include <atomic>
#include <mutex>
#include <condition_variable>

namespace gnodeb {

// =============================================================================
// Basic Type Definitions
// =============================================================================

using PowerWatts = double;          // Power consumption in Watts
using PowerdBm = double;            // Power in dBm
using FrequencyHz = uint64_t;       // Frequency in Hz
using BandwidthHz = uint32_t;       // Bandwidth in Hz
using TimeMs = uint64_t;            // Time in milliseconds
using TimeSeconds = uint32_t;       // Time in seconds
using Percentage = uint8_t;         // Percentage value (0-100)
using CellId = uint32_t;            // Cell identifier
using CarrierId = uint8_t;          // Carrier component identifier

// =============================================================================
// Power States Enumeration
// =============================================================================

/**
 * @brief gNodeB operational power states
 * 
 * Defines the various power states that a gNodeB can transition through
 * during normal operation and power-saving modes.
 */
enum class PowerState : uint8_t {
    ACTIVE_FULL = 0,        // Full power, all components active
    ACTIVE_NORMAL = 1,      // Normal operation, moderate power
    ACTIVE_LOW = 2,         // Low activity mode
    MICRO_SLEEP = 3,        // Short duration sleep (microseconds to milliseconds)
    LIGHT_SLEEP = 4,        // Light sleep mode (milliseconds to seconds)
    DEEP_SLEEP = 5,         // Deep sleep mode (seconds to minutes)
    SHUTDOWN = 6,           // Complete shutdown
    TRANSITIONING = 7       // In transition between states
};

/**
 * @brief Sleep mode capability levels
 */
enum class SleepCapability : uint8_t {
    NONE = 0,               // No sleep capability
    MICRO_SLEEP = 1,        // Can enter micro-sleep
    CELL_SHUTDOWN = 2,      // Can shutdown individual cells
    SYMBOL_TURN_OFF = 3,    // Can turn off specific symbols
    CARRIER_SHUTDOWN = 4,   // Can shutdown carriers
    DEEP_SLEEP = 5          // Full deep sleep capability
};

// =============================================================================
// Cell Configuration Structure
// =============================================================================

/**
 * @brief Cell configuration parameters
 */
struct CellConfig {
    CellId cell_id;
    FrequencyHz frequency;
    BandwidthHz bandwidth;
    uint8_t numerology;              // Subcarrier spacing configuration (mu)
    uint8_t num_tx_antennas;
    uint8_t num_rx_antennas;
    PowerdBm max_tx_power;
    PowerdBm reference_signal_power;
    bool enabled;
    
    CellConfig()
        : cell_id(0)
        , frequency(3500000000ULL)  // 3.5 GHz default
        , bandwidth(100000000)       // 100 MHz default
        , numerology(1)              // 30 kHz SCS
        , num_tx_antennas(4)
        , num_rx_antennas(4)
        , max_tx_power(43.0)         // 43 dBm
        , reference_signal_power(12.0)
        , enabled(true)
    {}
};

// =============================================================================
// Carrier Configuration Structure
// =============================================================================

/**
 * @brief Carrier component configuration
 */
struct CarrierConfig {
    CarrierId carrier_id;
    FrequencyHz center_frequency;
    BandwidthHz bandwidth;
    PowerdBm tx_power;
    bool active;
    bool power_save_eligible;
    
    CarrierConfig()
        : carrier_id(0)
        , center_frequency(0)
        , bandwidth(20000000)        // 20 MHz default
        , tx_power(40.0)
        , active(true)
        , power_save_eligible(true)
    {}
};

// =============================================================================
// Power Consumption Metrics
// =============================================================================

/**
 * @brief Detailed power consumption metrics for a gNodeB
 */
struct PowerMetrics {
    // Timestamp
    std::chrono::system_clock::time_point timestamp;
    
    // Power consumption breakdown (in Watts)
    PowerWatts total_power;
    PowerWatts rf_power;             // RF chain power
    PowerWatts baseband_power;       // Baseband processing power
    PowerWatts pa_power;             // Power amplifier power
    PowerWatts cooling_power;        // Cooling system power
    PowerWatts control_power;        // Control plane power
    
    // Traffic load metrics
    Percentage prb_utilization;      // Physical Resource Block utilization
    Percentage cpu_utilization;      // CPU utilization
    uint32_t active_ues;             // Number of active UEs
    double throughput_mbps;          // Current throughput in Mbps
    
    // Sleep statistics
    TimeMs time_in_micro_sleep;
    TimeMs time_in_light_sleep;
    TimeMs time_in_deep_sleep;
    uint32_t sleep_transitions;
    
    // Energy statistics (cumulative)
    double energy_consumed_kwh;      // Total energy consumed in kWh
    double energy_saved_kwh;         // Energy saved through power saving
    
    PowerMetrics()
        : timestamp(std::chrono::system_clock::now())
        , total_power(0.0)
        , rf_power(0.0)
        , baseband_power(0.0)
        , pa_power(0.0)
        , cooling_power(0.0)
        , control_power(0.0)
        , prb_utilization(0)
        , cpu_utilization(0)
        , active_ues(0)
        , throughput_mbps(0.0)
        , time_in_micro_sleep(0)
        , time_in_light_sleep(0)
        , time_in_deep_sleep(0)
        , sleep_transitions(0)
        , energy_consumed_kwh(0.0)
        , energy_saved_kwh(0.0)
    {}
};

// =============================================================================
// Power Saving Strategy Parameters
// =============================================================================

/**
 * @brief Configuration parameters for power saving strategies
 */
struct PowerSavingConfig {
    // General settings
    bool enabled;
    Percentage target_power_reduction;   // Target power reduction percentage
    
    // Micro-sleep settings
    bool micro_sleep_enabled;
    TimeMs micro_sleep_min_duration;     // Minimum micro-sleep duration
    TimeMs micro_sleep_max_duration;     // Maximum micro-sleep duration
    Percentage micro_sleep_load_threshold; // Load threshold for micro-sleep
    
    // Symbol shutdown settings
    bool symbol_shutdown_enabled;
    uint8_t symbols_to_shutdown;         // Number of DL symbols to shutdown
    
    // Cell dormancy settings
    bool cell_dormancy_enabled;
    Percentage cell_dormancy_load_threshold;
    TimeSeconds cell_dormancy_min_duration;
    
    // Carrier shutdown settings
    bool carrier_shutdown_enabled;
    Percentage carrier_shutdown_load_threshold;
    TimeSeconds carrier_shutdown_activation_delay;
    
    // Deep sleep settings
    bool deep_sleep_enabled;
    Percentage deep_sleep_load_threshold;
    TimeSeconds deep_sleep_min_duration;
    TimeSeconds deep_sleep_wakeup_time;  // Time to wake from deep sleep
    
    // AI/ML optimization settings
    bool ai_optimization_enabled;
    bool predictive_sleep_enabled;
    TimeSeconds prediction_window;
    
    PowerSavingConfig()
        : enabled(true)
        , target_power_reduction(25)
        , micro_sleep_enabled(true)
        , micro_sleep_min_duration(10)
        , micro_sleep_max_duration(100)
        , micro_sleep_load_threshold(30)
        , symbol_shutdown_enabled(true)
        , symbols_to_shutdown(4)
        , cell_dormancy_enabled(true)
        , cell_dormancy_load_threshold(20)
        , cell_dormancy_min_duration(60)
        , carrier_shutdown_enabled(true)
        , carrier_shutdown_load_threshold(15)
        , carrier_shutdown_activation_delay(300)
        , deep_sleep_enabled(true)
        , deep_sleep_load_threshold(5)
        , deep_sleep_min_duration(1800)
        , deep_sleep_wakeup_time(60)
        , ai_optimization_enabled(true)
        , predictive_sleep_enabled(true)
        , prediction_window(3600)
    {}
};

// =============================================================================
// Traffic Pattern Structure
// =============================================================================

/**
 * @brief Traffic pattern data for prediction
 */
struct TrafficPattern {
    std::chrono::system_clock::time_point timestamp;
    double load_factor;              // 0.0 to 1.0
    uint32_t connection_requests;
    uint32_t active_sessions;
    double uplink_throughput;
    double downlink_throughput;
    uint8_t hour_of_day;
    uint8_t day_of_week;
    
    TrafficPattern()
        : timestamp(std::chrono::system_clock::now())
        , load_factor(0.0)
        , connection_requests(0)
        , active_sessions(0)
        , uplink_throughput(0.0)
        , downlink_throughput(0.0)
        , hour_of_day(0)
        , day_of_week(0)
    {}
};

// =============================================================================
// Power Saving Action Structure
// =============================================================================

/**
 * @brief Represents a power saving action to be executed
 */
struct PowerSavingAction {
    enum class ActionType : uint8_t {
        NONE = 0,
        ENTER_MICRO_SLEEP,
        EXIT_MICRO_SLEEP,
        ENTER_LIGHT_SLEEP,
        EXIT_LIGHT_SLEEP,
        ENTER_DEEP_SLEEP,
        EXIT_DEEP_SLEEP,
        SHUTDOWN_CELL,
        ACTIVATE_CELL,
        SHUTDOWN_CARRIER,
        ACTIVATE_CARRIER,
        REDUCE_TX_POWER,
        INCREASE_TX_POWER,
        SYMBOL_SHUTDOWN,
        CARRIER_AGGREGATION_ADJUST
    };
    
    ActionType action_type;
    CellId target_cell;
    CarrierId target_carrier;
    PowerWatts power_reduction;      // Expected power reduction
    TimeMs duration;                 // Duration for temporary actions
    std::string reason;
    std::chrono::system_clock::time_point execution_time;
    bool executed;
    
    PowerSavingAction()
        : action_type(ActionType::NONE)
        , target_cell(0)
        , target_carrier(0)
        , power_reduction(0.0)
        , duration(0)
        , reason("")
        , execution_time(std::chrono::system_clock::now())
        , executed(false)
    {}
};

// =============================================================================
// gNodeB Status Structure
// =============================================================================

/**
 * @brief Complete status information for a gNodeB
 */
struct GNodeBStatus {
    // Identification
    std::string gnb_id;
    std::string site_name;
    double latitude;
    double longitude;
    
    // State
    PowerState current_state;
    PowerState previous_state;
    std::chrono::system_clock::time_point state_change_time;
    
    // Configuration
    std::vector<CellConfig> cells;
    std::vector<CarrierConfig> carriers;
    PowerSavingConfig power_saving_config;
    
    // Metrics
    PowerMetrics current_metrics;
    PowerMetrics historical_metrics_1h;
    PowerMetrics historical_metrics_24h;
    
    // Health
    bool healthy;
    std::string health_message;
    
    GNodeBStatus()
        : gnb_id("")
        , site_name("")
        , latitude(0.0)
        , longitude(0.0)
        , current_state(PowerState::ACTIVE_NORMAL)
        , previous_state(PowerState::ACTIVE_NORMAL)
        , state_change_time(std::chrono::system_clock::now())
        , healthy(true)
        , health_message("OK")
    {}
};

// =============================================================================
// Time Series Data Point
// =============================================================================

template<typename T>
struct TimeSeriesPoint {
    std::chrono::system_clock::time_point timestamp;
    T value;
    
    TimeSeriesPoint() : timestamp(std::chrono::system_clock::now()), value(T{}) {}
    TimeSeriesPoint(T val) : timestamp(std::chrono::system_clock::now()), value(val) {}
};

// =============================================================================
// Thread-Safe Queue for Event Processing
// =============================================================================

template<typename T>
class ThreadSafeQueue {
public:
    void push(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back(item);
        cond_var_.notify_one();
    }
    
    bool pop(T& item, TimeMs timeout_ms = 1000) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (cond_var_.wait_for(lock, std::chrono::milliseconds(timeout_ms),
                               [this] { return !queue_.empty(); })) {
            item = queue_.front();
            queue_.pop_front();
            return true;
        }
        return false;
    }
    
    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }
    
    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }
    
private:
    mutable std::mutex mutex_;
    std::condition_variable cond_var_;
    std::deque<T> queue_;
};

} // namespace gnodeb

#endif // GNODEB_TYPES_HPP
