/**
 * @file power_monitor.hpp
 * @brief 5G gNodeB Power Saving System - Power Monitor
 * 
 * Implements power monitoring, measurement, and metrics collection
 * for the gNodeB power saving system.
 * 
 * @author 5G Power Management Team
 * @version 1.0.0
 */

#ifndef POWER_MONITOR_HPP
#define POWER_MONITOR_HPP

#include "gnodeb_types.hpp"
#include <thread>
#include <atomic>
#include <fstream>
#include <iomanip>

namespace gnodeb {

/**
 * @brief Power measurement sample
 */
struct PowerSample {
    std::chrono::system_clock::time_point timestamp;
    PowerWatts instantaneous_power;
    double voltage;
    double current;
    double temperature;
    
    PowerSample()
        : timestamp(std::chrono::system_clock::now())
        , instantaneous_power(0.0)
        , voltage(0.0)
        , current(0.0)
        , temperature(0.0)
    {}
};

/**
 * @brief Statistics for a power metric
 */
struct MetricStatistics {
    double min;
    double max;
    double mean;
    double std_dev;
    double percentile_95;
    double percentile_99;
    size_t sample_count;
    
    MetricStatistics()
        : min(0.0), max(0.0), mean(0.0), std_dev(0.0)
        , percentile_95(0.0), percentile_99(0.0), sample_count(0)
    {}
};

/**
 * @brief Power Monitor for gNodeB
 * 
 * Provides real-time power monitoring, metrics collection,
 * and statistical analysis for power management decisions.
 */
class PowerMonitor {
public:
    /**
     * @brief Configuration for power monitor
     */
    struct Config {
        TimeMs sample_interval_ms = 100;        // 100ms sampling
        TimeMs aggregation_interval_ms = 1000;  // 1 second aggregation
        size_t history_size = 864000;           // 24 hours at 100ms
        bool enable_logging = true;
        std::string log_file_path = "/var/log/gnodeb/power.log";
        bool enable_alerts = true;
        PowerWatts alert_threshold_high = 5000.0;  // 5 kW alert
        PowerWatts alert_threshold_low = 100.0;    // 100 W low alert
    };
    
    /**
     * @brief Alert types
     */
    enum class AlertType : uint8_t {
        POWER_HIGH,
        POWER_LOW,
        TEMPERATURE_HIGH,
        POWER_SPIKE,
        ABNORMAL_CONSUMPTION
    };
    
    /**
     * @brief Alert structure
     */
    struct Alert {
        AlertType type;
        std::chrono::system_clock::time_point timestamp;
        std::string message;
        double value;
        double threshold;
    };
    
    using AlertCallback = std::function<void(const Alert&)>;
    
    explicit PowerMonitor(const Config& config = Config());
    ~PowerMonitor();
    
    /**
     * @brief Start monitoring
     */
    bool start();
    
    /**
     * @brief Stop monitoring
     */
    void stop();
    
    /**
     * @brief Check if monitoring is active
     */
    bool isRunning() const { return running_; }
    
    /**
     * @brief Get current power metrics
     */
    PowerMetrics getCurrentMetrics() const;
    
    /**
     * @brief Get latest power sample
     */
    PowerSample getLatestSample() const;
    
    /**
     * @brief Get power samples within time range
     */
    std::vector<PowerSample> getSamples(
        std::chrono::system_clock::time_point start,
        std::chrono::system_clock::time_point end) const;
    
    /**
     * @brief Get statistics for time period
     */
    MetricStatistics getStatistics(
        std::chrono::system_clock::time_point start,
        std::chrono::system_clock::time_point end) const;
    
    /**
     * @brief Get hourly power consumption
     */
    std::map<uint8_t, double> getHourlyConsumption() const;
    
    /**
     * @brief Get daily energy consumption
     */
    double getDailyEnergyConsumption() const;
    
    /**
     * @brief Get energy saved through power saving
     */
    double getEnergySaved() const;
    
    /**
     * @brief Update load metrics (called by traffic monitor)
     */
    void updateLoadMetrics(Percentage prb_util, Percentage cpu_util,
                          uint32_t active_ues, double throughput);
    
    /**
     * @brief Record power saving event
     */
    void recordPowerSaving(PowerWatts saved_power, TimeMs duration);
    
    /**
     * @brief Register alert callback
     */
    void setAlertCallback(AlertCallback callback) { alert_callback_ = callback; }
    
    /**
     * @brief Get configuration
     */
    const Config& getConfig() const { return config_; }
    
    /**
     * @brief Export metrics to file
     */
    bool exportMetrics(const std::string& filepath) const;
    
    /**
     * @brief Import metrics from file
     */
    bool importMetrics(const std::string& filepath);

private:
    Config config_;
    std::atomic<bool> running_;
    std::thread monitor_thread_;
    
    // Sample history
    mutable std::mutex samples_mutex_;
    std::deque<PowerSample> samples_;
    
    // Current metrics
    mutable std::mutex metrics_mutex_;
    PowerMetrics current_metrics_;
    PowerSample latest_sample_;
    
    // Load metrics
    Percentage prb_utilization_;
    Percentage cpu_utilization_;
    uint32_t active_ues_;
    double throughput_mbps_;
    
    // Energy tracking
    double total_energy_kwh_;
    double saved_energy_kwh_;
    
    // Alerts
    AlertCallback alert_callback_;
    std::vector<Alert> active_alerts_;
    
    // Logging
    std::ofstream log_file_;
    
    // Thread functions
    void monitorLoop();
    PowerSample readPowerSensor();
    void processSample(const PowerSample& sample);
    void checkAlerts(const PowerSample& sample);
    void logSample(const PowerSample& sample);
    
    // Utility functions
    double calculateEnergy(const PowerSample& sample) const;
    void updateStatistics();
};

/**
 * @brief Traffic Monitor component
 * 
 * Monitors traffic patterns and UE activity for power saving decisions.
 */
class TrafficMonitor {
public:
    struct Config {
        TimeMs observation_window_ms = 1000;
        size_t history_size = 3600;    // 1 hour at 1s intervals
        bool enable_prediction = true;
    };
    
    explicit TrafficMonitor(const Config& config = Config());
    
    /**
     * @brief Update traffic statistics
     */
    void updateTrafficStats(
        uint32_t active_ues,
        double dl_throughput_mbps,
        double ul_throughput_mbps,
        uint32_t prb_used,
        uint32_t prb_total);
    
    /**
     * @brief Get current load factor (0.0 to 1.0)
     */
    double getCurrentLoadFactor() const;
    
    /**
     * @brief Get traffic trend (-1.0 to +1.0)
     */
    double getTrafficTrend() const;
    
    /**
     * @brief Check if traffic is increasing
     */
    bool isTrafficIncreasing() const;
    
    /**
     * @brief Check if traffic is decreasing
     */
    bool isTrafficDecreasing() const;
    
    /**
     * @brief Get average load over period
     */
    double getAverageLoad(TimeSeconds period) const;
    
    /**
     * @brief Get peak load in period
     */
    double getPeakLoad(TimeSeconds period) const;
    
    /**
     * @brief Predict future load
     */
    double predictLoad(TimeSeconds future_time) const;
    
    /**
     * @brief Get traffic pattern for current time
     */
    TrafficPattern getCurrentPattern() const;
    
    /**
     * @brief Get traffic history
     */
    std::vector<TrafficPattern> getHistory() const;

private:
    Config config_;
    mutable std::mutex mutex_;
    std::deque<TrafficPattern> traffic_history_;
    
    // Current state
    double current_load_factor_;
    double current_dl_throughput_;
    double current_ul_throughput_;
    uint32_t current_active_ues_;
    
    // Statistics
    double load_sum_;
    size_t sample_count_;
};

/**
 * @brief Performance Counter Monitor
 * 
 * Monitors hardware performance counters for power-related metrics.
 */
class PerformanceCounterMonitor {
public:
    struct Counters {
        uint64_t cycles;
        uint64_t instructions;
        uint64_t cache_misses;
        uint64_t cache_references;
        uint64_t branch_misses;
        double ipc;             // Instructions per cycle
        double cache_miss_rate;
    };
    
    PerformanceCounterMonitor();
    ~PerformanceCounterMonitor() = default;
    
    /**
     * @brief Read current counters
     */
    Counters readCounters() const;
    
    /**
     * @brief Get CPU utilization
     */
    Percentage getCpuUtilization() const;
    
    /**
     * @brief Get memory bandwidth usage
     */
    double getMemoryBandwidth() const;
    
    /**
     * @brief Reset counters
     */
    void reset();

private:
    std::chrono::system_clock::time_point last_read_time_;
    Counters last_counters_;
    Counters delta_counters_;
};

} // namespace gnodeb

#endif // POWER_MONITOR_HPP
