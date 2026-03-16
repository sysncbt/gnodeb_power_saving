/**
 * @file power_monitor.cpp
 * @brief Implementation of Power Monitor
 */

#include "power_monitor.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <numeric>
#include <cmath>

namespace gnodeb {

// =============================================================================
// PowerMonitor Implementation
// =============================================================================

PowerMonitor::PowerMonitor(const Config& config)
    : config_(config)
    , running_(false)
    , total_energy_kwh_(0.0)
    , saved_energy_kwh_(0.0)
{
}

PowerMonitor::~PowerMonitor() {
    stop();
    if (log_file_.is_open()) {
        log_file_.close();
    }
}

bool PowerMonitor::start() {
    if (running_) return true;
    
    running_ = true;
    
    // Open log file
    if (config_.enable_logging) {
        log_file_.open(config_.log_file_path, std::ios::app);
    }
    
    // Start monitoring thread
    monitor_thread_ = std::thread(&PowerMonitor::monitorLoop, this);
    
    return true;
}

void PowerMonitor::stop() {
    if (!running_) return;
    
    running_ = false;
    
    if (monitor_thread_.joinable()) {
        monitor_thread_.join();
    }
    
    if (log_file_.is_open()) {
        log_file_.close();
    }
}

void PowerMonitor::monitorLoop() {
    while (running_) {
        auto start = std::chrono::high_resolution_clock::now();
        
        // Read power sensor
        PowerSample sample = readPowerSensor();
        
        // Process sample
        processSample(sample);
        
        // Check alerts
        if (config_.enable_alerts) {
            checkAlerts(sample);
        }
        
        // Log sample
        if (config_.enable_logging) {
            logSample(sample);
        }
        
        // Sleep for remainder of interval
        auto elapsed = std::chrono::high_resolution_clock::now() - start;
        auto sleep_time = std::chrono::milliseconds(config_.sample_interval_ms) - 
                          std::chrono::duration_cast<std::chrono::milliseconds>(elapsed);
        
        if (sleep_time.count() > 0) {
            std::this_thread::sleep_for(sleep_time);
        }
    }
}

PowerSample PowerMonitor::readPowerSensor() {
    PowerSample sample;
    sample.timestamp = std::chrono::system_clock::now();
    
    // In a real implementation, this would read from hardware sensors
    // For simulation, we generate realistic values based on state
    
    // Read from sysfs or hardware interface
    // Example paths on Linux:
    // /sys/class/hwmon/hwmon0/power1_input (power in microWatts)
    // /sys/class/powercap/intel-rapl/intel-rapl:0/energy_uj
    
    // Simulated reading
    std::ifstream power_file("/sys/class/powercap/intel-rapl/intel-rapl:0/energy_uj");
    if (power_file.is_open()) {
        uint64_t energy_uj;
        power_file >> energy_uj;
        // Convert to instantaneous power (this is actually energy, would need differencing)
    }
    
    // For demonstration, use simulated values
    // In production, this would interface with actual power measurement hardware
    sample.instantaneous_power = 500.0 + (std::rand() % 1000);  // 500-1500W range
    sample.voltage = 48.0 + (std::rand() % 2);  // 48-50V
    sample.current = sample.instantaneous_power / sample.voltage;
    sample.temperature = 35.0 + (std::rand() % 20);  // 35-55°C
    
    return sample;
}

void PowerMonitor::processSample(const PowerSample& sample) {
    std::lock_guard<std::mutex> lock(samples_mutex_);
    
    // Add to history
    samples_.push_back(sample);
    
    // Trim history
    while (samples_.size() > config_.history_size) {
        samples_.pop_front();
    }
    
    // Update latest sample
    latest_sample_ = sample;
    
    // Update metrics
    {
        std::lock_guard<std::mutex> metrics_lock(metrics_mutex_);
        current_metrics_.timestamp = sample.timestamp;
        current_metrics_.total_power = sample.instantaneous_power;
        current_metrics_.prb_utilization = prb_utilization_;
        current_metrics_.cpu_utilization = cpu_utilization_;
        current_metrics_.active_ues = active_ues_;
        current_metrics_.throughput_mbps = throughput_mbps_;
        
        // Update energy
        double energy_increment = calculateEnergy(sample);
        total_energy_kwh_ += energy_increment;
        current_metrics_.energy_consumed_kwh = total_energy_kwh_;
        current_metrics_.energy_saved_kwh = saved_energy_kwh_;
    }
}

void PowerMonitor::checkAlerts(const PowerSample& sample) {
    if (sample.instantaneous_power > config_.alert_threshold_high) {
        Alert alert;
        alert.type = AlertType::POWER_HIGH;
        alert.timestamp = sample.timestamp;
        alert.message = "Power consumption exceeded high threshold";
        alert.value = sample.instantaneous_power;
        alert.threshold = config_.alert_threshold_high;
        
        if (alert_callback_) {
            alert_callback_(alert);
        }
        active_alerts_.push_back(alert);
    }
    
    if (sample.temperature > 70.0) {  // 70°C threshold
        Alert alert;
        alert.type = AlertType::TEMPERATURE_HIGH;
        alert.timestamp = sample.timestamp;
        alert.message = "Temperature exceeded safe threshold";
        alert.value = sample.temperature;
        alert.threshold = 70.0;
        
        if (alert_callback_) {
            alert_callback_(alert);
        }
        active_alerts_.push_back(alert);
    }
}

void PowerMonitor::logSample(const PowerSample& sample) {
    if (!log_file_.is_open()) return;
    
    auto time_t = std::chrono::system_clock::to_time_t(sample.timestamp);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        sample.timestamp.time_since_epoch()) % 1000;
    
    log_file_ << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S")
              << "." << std::setfill('0') << std::setw(3) << ms.count()
              << "," << sample.instantaneous_power
              << "," << sample.voltage
              << "," << sample.current
              << "," << sample.temperature
              << std::endl;
}

PowerMetrics PowerMonitor::getCurrentMetrics() const {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    return current_metrics_;
}

PowerSample PowerMonitor::getLatestSample() const {
    std::lock_guard<std::mutex> lock(samples_mutex_);
    return latest_sample_;
}

std::vector<PowerSample> PowerMonitor::getSamples(
    std::chrono::system_clock::time_point start,
    std::chrono::system_clock::time_point end) const {
    
    std::lock_guard<std::mutex> lock(samples_mutex_);
    std::vector<PowerSample> result;
    
    for (const auto& sample : samples_) {
        if (sample.timestamp >= start && sample.timestamp <= end) {
            result.push_back(sample);
        }
    }
    
    return result;
}

MetricStatistics PowerMonitor::getStatistics(
    std::chrono::system_clock::time_point start,
    std::chrono::system_clock::time_point end) const {
    
    auto samples = getSamples(start, end);
    MetricStatistics stats;
    
    if (samples.empty()) {
        return stats;
    }
    
    std::vector<double> powers;
    powers.reserve(samples.size());
    
    for (const auto& sample : samples) {
        powers.push_back(sample.instantaneous_power);
    }
    
    stats.sample_count = powers.size();
    
    // Min, Max
    auto [min_it, max_it] = std::minmax_element(powers.begin(), powers.end());
    stats.min = *min_it;
    stats.max = *max_it;
    
    // Mean
    stats.mean = std::accumulate(powers.begin(), powers.end(), 0.0) / powers.size();
    
    // Standard deviation
    double sq_sum = 0.0;
    for (double p : powers) {
        sq_sum += (p - stats.mean) * (p - stats.mean);
    }
    stats.std_dev = std::sqrt(sq_sum / powers.size());
    
    // Percentiles
    std::sort(powers.begin(), powers.end());
    stats.percentile_95 = powers[static_cast<size_t>(powers.size() * 0.95)];
    stats.percentile_99 = powers[static_cast<size_t>(powers.size() * 0.99)];
    
    return stats;
}

std::map<uint8_t, double> PowerMonitor::getHourlyConsumption() const {
    std::lock_guard<std::mutex> lock(samples_mutex_);
    std::map<uint8_t, double> hourly;
    
    for (const auto& sample : samples_) {
        auto time_t = std::chrono::system_clock::to_time_t(sample.timestamp);
        std::tm tm = *std::localtime(&time_t);
        uint8_t hour = tm.tm_hour;
        
        hourly[hour] += calculateEnergy(sample);
    }
    
    return hourly;
}

double PowerMonitor::getDailyEnergyConsumption() const {
    return total_energy_kwh_;
}

double PowerMonitor::getEnergySaved() const {
    return saved_energy_kwh_;
}

void PowerMonitor::updateLoadMetrics(Percentage prb_util, Percentage cpu_util,
                                      uint32_t active_ues, double throughput) {
    prb_utilization_ = prb_util;
    cpu_utilization_ = cpu_util;
    active_ues_ = active_ues;
    throughput_mbps_ = throughput;
}

void PowerMonitor::recordPowerSaving(PowerWatts saved_power, TimeMs duration) {
    // Convert to kWh
    double energy_saved = (saved_power * duration) / (1000.0 * 3600.0 * 1000.0);
    saved_energy_kwh_ += energy_saved;
}

double PowerMonitor::calculateEnergy(const PowerSample& sample) const {
    // Energy in kWh = Power(W) * Time(h) / 1000
    // Assuming sample_interval_ms between samples
    return (sample.instantaneous_power * config_.sample_interval_ms) / 
           (1000.0 * 3600.0 * 1000.0);
}

bool PowerMonitor::exportMetrics(const std::string& filepath) const {
    std::ofstream file(filepath);
    if (!file.is_open()) {
        return false;
    }
    
    std::lock_guard<std::mutex> lock(samples_mutex_);
    
    file << "timestamp,power_w,voltage_v,current_a,temp_c\n";
    
    for (const auto& sample : samples_) {
        auto time_t = std::chrono::system_clock::to_time_t(sample.timestamp);
        file << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S")
             << "," << sample.instantaneous_power
             << "," << sample.voltage
             << "," << sample.current
             << "," << sample.temperature
             << "\n";
    }
    
    return true;
}

bool PowerMonitor::importMetrics(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        return false;
    }
    
    std::lock_guard<std::mutex> lock(samples_mutex_);
    samples_.clear();
    
    std::string line;
    std::getline(file, line);  // Skip header
    
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string token;
        PowerSample sample;
        
        // Parse timestamp (simplified)
        std::getline(ss, token, ',');
        
        std::getline(ss, token, ',');
        sample.instantaneous_power = std::stod(token);
        
        std::getline(ss, token, ',');
        sample.voltage = std::stod(token);
        
        std::getline(ss, token, ',');
        sample.current = std::stod(token);
        
        std::getline(ss, token, ',');
        sample.temperature = std::stod(token);
        
        samples_.push_back(sample);
    }
    
    return true;
}

// =============================================================================
// TrafficMonitor Implementation
// =============================================================================

TrafficMonitor::TrafficMonitor(const Config& config)
    : config_(config)
    , current_load_factor_(0.0)
    , current_dl_throughput_(0.0)
    , current_ul_throughput_(0.0)
    , current_active_ues_(0)
    , load_sum_(0.0)
    , sample_count_(0)
{
}

void TrafficMonitor::updateTrafficStats(
    uint32_t active_ues,
    double dl_throughput_mbps,
    double ul_throughput_mbps,
    uint32_t prb_used,
    uint32_t prb_total) {
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    current_active_ues_ = active_ues;
    current_dl_throughput_ = dl_throughput_mbps;
    current_ul_throughput_ = ul_throughput_mbps;
    
    // Calculate load factor
    if (prb_total > 0) {
        current_load_factor_ = static_cast<double>(prb_used) / prb_total;
    }
    
    // Update history
    TrafficPattern pattern;
    pattern.load_factor = current_load_factor_;
    pattern.active_sessions = active_ues;
    pattern.uplink_throughput = ul_throughput_mbps;
    pattern.downlink_throughput = dl_throughput_mbps;
    
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&time_t);
    pattern.hour_of_day = tm.tm_hour;
    pattern.day_of_week = tm.tm_wday;
    
    traffic_history_.push_back(pattern);
    
    // Trim history
    while (traffic_history_.size() > config_.history_size) {
        traffic_history_.pop_front();
    }
    
    // Update running statistics
    load_sum_ += current_load_factor_;
    sample_count_++;
}

double TrafficMonitor::getCurrentLoadFactor() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_load_factor_;
}

double TrafficMonitor::getTrafficTrend() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (traffic_history_.size() < 10) {
        return 0.0;
    }
    
    // Calculate trend from last 10 samples
    size_t n = std::min(size_t(10), traffic_history_.size());
    double sum_x = 0, sum_y = 0, sum_xy = 0, sum_x2 = 0;
    
    auto it = traffic_history_.rbegin();
    for (size_t i = 0; i < n && it != traffic_history_.rend(); ++i, ++it) {
        sum_x += i;
        sum_y += it->load_factor;
        sum_xy += i * it->load_factor;
        sum_x2 += i * i;
    }
    
    double slope = (n * sum_xy - sum_x * sum_y) / (n * sum_x2 - sum_x * sum_x);
    return slope * 10;  // Scale for better interpretability
}

bool TrafficMonitor::isTrafficIncreasing() const {
    return getTrafficTrend() > 0.1;
}

bool TrafficMonitor::isTrafficDecreasing() const {
    return getTrafficTrend() < -0.1;
}

double TrafficMonitor::getAverageLoad(TimeSeconds period) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    size_t samples = period;  // Assuming 1 sample per second
    if (samples == 0 || traffic_history_.empty()) {
        return current_load_factor_;
    }
    
    double sum = 0.0;
    size_t count = 0;
    
    for (auto it = traffic_history_.rbegin();
         it != traffic_history_.rend() && count < samples;
         ++it, ++count) {
        sum += it->load_factor;
    }
    
    return sum / count;
}

double TrafficMonitor::getPeakLoad(TimeSeconds period) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    size_t samples = period;
    double peak = 0.0;
    size_t count = 0;
    
    for (auto it = traffic_history_.rbegin();
         it != traffic_history_.rend() && count < samples;
         ++it, ++count) {
        peak = std::max(peak, it->load_factor);
    }
    
    return peak;
}

double TrafficMonitor::predictLoad(TimeSeconds future_time) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!config_.enable_prediction || traffic_history_.empty()) {
        return current_load_factor_;
    }
    
    // Simple linear extrapolation
    double trend = getTrafficTrend();
    double predicted = current_load_factor_ + trend * (future_time / 60.0);
    
    return std::max(0.0, std::min(1.0, predicted));
}

TrafficPattern TrafficMonitor::getCurrentPattern() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (traffic_history_.empty()) {
        return TrafficPattern();
    }
    
    return traffic_history_.back();
}

std::vector<TrafficPattern> TrafficMonitor::getHistory() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::vector<TrafficPattern>(traffic_history_.begin(), traffic_history_.end());
}

// =============================================================================
// PerformanceCounterMonitor Implementation
// =============================================================================

PerformanceCounterMonitor::PerformanceCounterMonitor()
    : last_read_time_(std::chrono::system_clock::now())
{
}

PerformanceCounterMonitor::Counters PerformanceCounterMonitor::readCounters() const {
    Counters counters;
    
    // In production, read from perf events or /proc/stat
    // For simulation, generate reasonable values
    
    std::ifstream stat_file("/proc/stat");
    if (stat_file.is_open()) {
        std::string line;
        std::getline(stat_file, line);
        // Parse CPU line for utilization
    }
    
    // Simulated values
    counters.cycles = 3000000000ULL;  // 3 GHz
    counters.instructions = 2000000000ULL;
    counters.cache_misses = 50000000ULL;
    counters.cache_references = 500000000ULL;
    counters.branch_misses = 10000000ULL;
    
    counters.ipc = static_cast<double>(counters.instructions) / counters.cycles;
    counters.cache_miss_rate = static_cast<double>(counters.cache_misses) / 
                                counters.cache_references;
    
    return counters;
}

Percentage PerformanceCounterMonitor::getCpuUtilization() const {
    auto counters = readCounters();
    
    // Approximate CPU utilization from IPC
    // Typical max IPC for modern CPUs is ~4, so utilization ~ IPC/4 * 100
    double utilization = std::min(100.0, counters.ipc / 4.0 * 100);
    
    return static_cast<Percentage>(utilization);
}

double PerformanceCounterMonitor::getMemoryBandwidth() const {
    // Would need to read from memory controller counters
    // Return simulated value in GB/s
    return 20.0 + (std::rand() % 30);
}

void PerformanceCounterMonitor::reset() {
    last_read_time_ = std::chrono::system_clock::now();
    last_counters_ = Counters{};
}

} // namespace gnodeb
