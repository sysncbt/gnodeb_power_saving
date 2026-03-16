/**
 * @file power_saving_algorithms.cpp
 * @brief Implementation of Power Saving Algorithms
 */

#include "power_saving_algorithms.hpp"
#include <algorithm>
#include <numeric>
#include <cmath>

namespace gnodeb {

// =============================================================================
// MicroSleepAlgorithm Implementation
// =============================================================================

MicroSleepAlgorithm::MicroSleepAlgorithm(const Config& config)
    : config_(config)
    , estimated_savings_(0.0)
    , in_micro_sleep_(false)
    , total_sleep_time_(0)
{
}

std::vector<PowerSavingAction> MicroSleepAlgorithm::evaluate(
    const GNodeBStatus& status,
    const PowerMetrics& metrics) {
    
    std::vector<PowerSavingAction> actions;
    
    if (!enabled_ || !config_.enabled) {
        return actions;
    }
    
    // Update load history
    updateLoadHistory(metrics.prb_utilization);
    
    if (shouldEnterMicroSleep()) {
        PowerSavingAction action;
        action.action_type = PowerSavingAction::ActionType::ENTER_MICRO_SLEEP;
        action.power_reduction = calculateOptimalSleepDuration() * 
                                  BASE_POWER_SAVING / 1000.0;
        action.duration = calculateOptimalSleepDuration();
        action.reason = "Low load detected: " + 
                        std::to_string(metrics.prb_utilization) + "%";
        action.execution_time = std::chrono::system_clock::now();
        actions.push_back(action);
        
        in_micro_sleep_ = true;
        estimated_savings_ += action.power_reduction;
    } else if (shouldExitMicroSleep() && in_micro_sleep_) {
        PowerSavingAction action;
        action.action_type = PowerSavingAction::ActionType::EXIT_MICRO_SLEEP;
        action.reason = "Load increased above threshold";
        action.execution_time = std::chrono::system_clock::now();
        actions.push_back(action);
        
        in_micro_sleep_ = false;
    }
    
    return actions;
}

PowerWatts MicroSleepAlgorithm::getEstimatedSavings() const {
    return estimated_savings_;
}

bool MicroSleepAlgorithm::isApplicable(const GNodeBStatus& status) const {
    return status.current_state == PowerState::ACTIVE_NORMAL ||
           status.current_state == PowerState::ACTIVE_LOW;
}

void MicroSleepAlgorithm::updateLoadHistory(Percentage load) {
    load_history_.push_back(load);
    
    // Keep only recent history
    size_t max_size = config_.observation_window_ms / 10;  // Assuming 10ms samples
    while (load_history_.size() > max_size) {
        load_history_.pop_front();
    }
}

bool MicroSleepAlgorithm::shouldEnterMicroSleep() const {
    if (load_history_.size() < config_.min_consecutive_low_load) {
        return false;
    }
    
    // Check if last N samples are below threshold
    size_t count = 0;
    for (auto it = load_history_.rbegin(); 
         it != load_history_.rend() && count < config_.min_consecutive_low_load;
         ++it, ++count) {
        if (*it > config_.activation_threshold) {
            return false;
        }
    }
    
    return true;
}

bool MicroSleepAlgorithm::shouldExitMicroSleep() const {
    if (load_history_.empty()) {
        return true;
    }
    
    return load_history_.back() > config_.deactivation_threshold;
}

TimeMs MicroSleepAlgorithm::calculateOptimalSleepDuration() const {
    if (load_history_.empty()) {
        return config_.min_sleep_duration;
    }
    
    // Calculate average load
    double avg_load = std::accumulate(load_history_.begin(), 
                                       load_history_.end(), 0.0) / 
                      load_history_.size();
    
    // Higher duration for lower load
    double load_factor = 1.0 - (avg_load / 100.0);
    TimeMs duration = config_.min_sleep_duration + 
                      static_cast<TimeMs>(load_factor * 
                      (config_.max_sleep_duration - config_.min_sleep_duration));
    
    return std::min(duration, config_.max_sleep_duration);
}

// =============================================================================
// CellDormancyAlgorithm Implementation
// =============================================================================

CellDormancyAlgorithm::CellDormancyAlgorithm(const Config& config)
    : config_(config)
    , total_estimated_savings_(0.0)
{
}

std::vector<PowerSavingAction> CellDormancyAlgorithm::evaluate(
    const GNodeBStatus& status,
    const PowerMetrics& metrics) {
    
    std::vector<PowerSavingAction> actions;
    
    if (!enabled_ || !config_.enabled) {
        return actions;
    }
    
    double load_factor = metrics.prb_utilization / 100.0;
    
    for (const auto& cell : status.cells) {
        if (!cell.enabled) continue;
        
        auto dormant_it = dormant_cells_.find(cell.cell_id);
        bool is_dormant = (dormant_it != dormant_cells_.end());
        
        if (!is_dormant && shouldCellGoDormant(cell.cell_id, metrics)) {
            PowerSavingAction action;
            action.action_type = PowerSavingAction::ActionType::SHUTDOWN_CELL;
            action.target_cell = cell.cell_id;
            action.power_reduction = calculateCellPowerSaving(cell);
            action.reason = "Low traffic load: " + 
                           std::to_string(static_cast<int>(load_factor * 100)) + "%";
            action.execution_time = std::chrono::system_clock::now();
            actions.push_back(action);
            
            dormant_cells_[cell.cell_id] = std::chrono::system_clock::now();
            total_estimated_savings_ += action.power_reduction;
            
        } else if (is_dormant && shouldCellWakeUp(cell.cell_id, metrics)) {
            PowerSavingAction action;
            action.action_type = PowerSavingAction::ActionType::ACTIVATE_CELL;
            action.target_cell = cell.cell_id;
            action.reason = "Traffic load increased";
            action.execution_time = std::chrono::system_clock::now();
            actions.push_back(action);
            
            dormant_cells_.erase(cell.cell_id);
        }
    }
    
    return actions;
}

PowerWatts CellDormancyAlgorithm::getEstimatedSavings() const {
    return total_estimated_savings_;
}

bool CellDormancyAlgorithm::isApplicable(const GNodeBStatus& status) const {
    return status.cells.size() > 1;  // Need multiple cells for dormancy
}

bool CellDormancyAlgorithm::shouldCellGoDormant(CellId cell_id, 
                                                 const PowerMetrics& metrics) const {
    return metrics.prb_utilization < config_.activation_threshold;
}

bool CellDormancyAlgorithm::shouldCellWakeUp(CellId cell_id,
                                              const PowerMetrics& metrics) const {
    if (!config_.allowEmergencyWakeup && 
        metrics.prb_utilization > 90) {
        return true;  // Emergency wakeup
    }
    
    return metrics.prb_utilization > config_.deactivation_threshold;
}

std::vector<CellId> CellDormancyAlgorithm::getDormantCells() const {
    std::vector<CellId> result;
    for (const auto& [cell_id, time] : dormant_cells_) {
        result.push_back(cell_id);
    }
    return result;
}

PowerWatts CellDormancyAlgorithm::calculateCellPowerSaving(const CellConfig& cell) const {
    // Estimate power saving based on bandwidth and antenna count
    // Base power ~ 100W per 100MHz, scales with bandwidth
    double base_power = 100.0;
    double bandwidth_factor = cell.bandwidth / 100000000.0;
    double antenna_factor = cell.num_tx_antennas / 4.0;
    
    return base_power * bandwidth_factor * antenna_factor;
}

// =============================================================================
// CarrierShutdownAlgorithm Implementation
// =============================================================================

CarrierShutdownAlgorithm::CarrierShutdownAlgorithm(const Config& config)
    : config_(config)
    , total_estimated_savings_(0.0)
{
}

std::vector<PowerSavingAction> CarrierShutdownAlgorithm::evaluate(
    const GNodeBStatus& status,
    const PowerMetrics& metrics) {
    
    std::vector<PowerSavingAction> actions;
    
    if (!enabled_ || !config_.enabled) {
        return actions;
    }
    
    double load_factor = metrics.prb_utilization / 100.0;
    
    // Count active carriers
    size_t active_count = 0;
    for (const auto& carrier : status.carriers) {
        if (carrier.active) active_count++;
    }
    
    for (const auto& carrier : status.carriers) {
        if (!carrier.power_save_eligible) continue;
        
        auto shutdown_it = shutdown_carriers_.find(carrier.carrier_id);
        bool is_shutdown = (shutdown_it != shutdown_carriers_.end());
        
        if (!is_shutdown && active_count > config_.min_active_carriers) {
            if (canShutdownCarrier(carrier.carrier_id, status)) {
                // Check for pending shutdown
                auto pending_it = pending_shutdown_.find(carrier.carrier_id);
                if (pending_it == pending_shutdown_.end()) {
                    // Start delay timer
                    pending_shutdown_[carrier.carrier_id] = 
                        std::chrono::system_clock::now();
                } else {
                    // Check if delay has elapsed
                    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                        std::chrono::system_clock::now() - pending_it->second);
                    
                    if (elapsed.count() >= config_.activation_delay) {
                        PowerSavingAction action;
                        action.action_type = PowerSavingAction::ActionType::SHUTDOWN_CARRIER;
                        action.target_carrier = carrier.carrier_id;
                        action.power_reduction = calculateCarrierPowerSaving(carrier);
                        action.reason = "Low load: " + 
                                       std::to_string(static_cast<int>(load_factor * 100)) + "%";
                        action.execution_time = std::chrono::system_clock::now();
                        actions.push_back(action);
                        
                        shutdown_carriers_[carrier.carrier_id] = 
                            std::chrono::system_clock::now();
                        pending_shutdown_.erase(carrier.carrier_id);
                        active_count--;
                        total_estimated_savings_ += action.power_reduction;
                    }
                }
            }
        } else if (is_shutdown && load_factor * 100 > config_.deactivation_threshold) {
            PowerSavingAction action;
            action.action_type = PowerSavingAction::ActionType::ACTIVATE_CARRIER;
            action.target_carrier = carrier.carrier_id;
            action.reason = "Load increased above threshold";
            action.execution_time = std::chrono::system_clock::now();
            actions.push_back(action);
            
            shutdown_carriers_.erase(carrier.carrier_id);
        }
    }
    
    return actions;
}

PowerWatts CarrierShutdownAlgorithm::getEstimatedSavings() const {
    return total_estimated_savings_;
}

bool CarrierShutdownAlgorithm::isApplicable(const GNodeBStatus& status) const {
    return status.carriers.size() > 1;  // Need carrier aggregation
}

std::vector<CarrierId> CarrierShutdownAlgorithm::getShutdownCarriers() const {
    std::vector<CarrierId> result;
    for (const auto& [carrier_id, time] : shutdown_carriers_) {
        result.push_back(carrier_id);
    }
    return result;
}

bool CarrierShutdownAlgorithm::canShutdownCarrier(CarrierId carrier_id,
                                                   const GNodeBStatus& status) const {
    // Don't shutdown if load is above threshold
    // This is checked externally
    
    // Don't shutdown primary carrier if configured
    if (config_.prioritize_primary_carrier && carrier_id == 0) {
        return false;
    }
    
    return true;
}

PowerWatts CarrierShutdownAlgorithm::calculateCarrierPowerSaving(
    const CarrierConfig& carrier) const {
    // Estimate based on bandwidth
    double base_power = 50.0;  // ~50W per 20MHz carrier
    double bandwidth_factor = carrier.bandwidth / 20000000.0;
    
    return base_power * bandwidth_factor;
}

// =============================================================================
// SymbolShutdownAlgorithm Implementation
// =============================================================================

SymbolShutdownAlgorithm::SymbolShutdownAlgorithm(const Config& config)
    : config_(config)
    , total_estimated_savings_(0.0)
{
}

std::vector<PowerSavingAction> SymbolShutdownAlgorithm::evaluate(
    const GNodeBStatus& status,
    const PowerMetrics& metrics) {
    
    std::vector<PowerSavingAction> actions;
    
    if (!enabled_ || !config_.enabled) {
        return actions;
    }
    
    if (metrics.prb_utilization < config_.activation_threshold) {
        // Calculate symbols to shutdown
        uint8_t symbols_to_shutdown = static_cast<uint8_t>(
            (1.0 - metrics.prb_utilization / 100.0) * config_.max_symbols_shutdown);
        
        auto shutdown_symbols = calculateShutdownSymbols(status, symbols_to_shutdown);
        
        if (!shutdown_symbols.empty()) {
            PowerSavingAction action;
            action.action_type = PowerSavingAction::ActionType::SYMBOL_SHUTDOWN;
            
            // Calculate power saving
            action.power_reduction = status.current_metrics.total_power * 
                                     SYMBOL_POWER_FRACTION * shutdown_symbols.size();
            action.reason = "Symbol shutdown: " + 
                           std::to_string(shutdown_symbols.size()) + " symbols";
            action.execution_time = std::chrono::system_clock::now();
            actions.push_back(action);
            
            current_shutdown_symbols_ = shutdown_symbols;
            total_estimated_savings_ += action.power_reduction;
        }
    } else {
        // Clear shutdown symbols
        if (!current_shutdown_symbols_.empty()) {
            current_shutdown_symbols_.clear();
        }
    }
    
    return actions;
}

std::vector<uint8_t> SymbolShutdownAlgorithm::calculateShutdownSymbols(
    const GNodeBStatus& status,
    uint8_t num_symbols_to_shutdown) const {
    
    std::vector<uint8_t> shutdown_symbols;
    
    // 14 symbols per slot in normal CP
    constexpr uint8_t SYMBOLS_PER_SLOT = 14;
    
    // Always preserve first symbols (SSB, PDCCH)
    for (uint8_t sym = 2; sym < SYMBOLS_PER_SLOT && 
                          shutdown_symbols.size() < num_symbols_to_shutdown; ++sym) {
        if (config_.preserve_ssb_symbols && sym < 4) continue;
        if (config_.preserve_pdcch_symbols && sym < 3) continue;
        
        shutdown_symbols.push_back(sym);
    }
    
    return shutdown_symbols;
}

PowerWatts SymbolShutdownAlgorithm::getEstimatedSavings() const {
    return total_estimated_savings_;
}

bool SymbolShutdownAlgorithm::isApplicable(const GNodeBStatus& status) const {
    return status.current_state == PowerState::ACTIVE_NORMAL;
}

// =============================================================================
// DeepSleepAlgorithm Implementation
// =============================================================================

DeepSleepAlgorithm::DeepSleepAlgorithm(const Config& config)
    : config_(config)
    , in_deep_sleep_(false)
    , total_estimated_savings_(0.0)
{
}

std::vector<PowerSavingAction> DeepSleepAlgorithm::evaluate(
    const GNodeBStatus& status,
    const PowerMetrics& metrics) {
    
    std::vector<PowerSavingAction> actions;
    
    if (!enabled_ || !config_.enabled) {
        return actions;
    }
    
    if (!in_deep_sleep_ && shouldEnterDeepSleep(metrics)) {
        PowerSavingAction action;
        action.action_type = PowerSavingAction::ActionType::ENTER_DEEP_SLEEP;
        
        // Significant power savings in deep sleep
        // Can save up to 90% of power
        action.power_reduction = status.current_metrics.total_power * 0.9;
        action.reason = "Very low traffic load: " + 
                       std::to_string(metrics.prb_utilization) + "%";
        action.duration = config_.min_sleep_duration * 1000;  // Convert to ms
        action.execution_time = std::chrono::system_clock::now();
        actions.push_back(action);
        
        in_deep_sleep_ = true;
        sleep_start_time_ = std::chrono::system_clock::now();
        total_estimated_savings_ += action.power_reduction;
        
    } else if (in_deep_sleep_ && shouldExitDeepSleep(metrics)) {
        PowerSavingAction action;
        action.action_type = PowerSavingAction::ActionType::EXIT_DEEP_SLEEP;
        action.reason = "Traffic load recovered";
        action.execution_time = std::chrono::system_clock::now();
        actions.push_back(action);
        
        in_deep_sleep_ = false;
    }
    
    return actions;
}

PowerWatts DeepSleepAlgorithm::getEstimatedSavings() const {
    return total_estimated_savings_;
}

bool DeepSleepAlgorithm::isApplicable(const GNodeBStatus& status) const {
    // Deep sleep is a major state, only applicable from light sleep or active low
    return status.current_state == PowerState::LIGHT_SLEEP ||
           status.current_state == PowerState::ACTIVE_LOW;
}

bool DeepSleepAlgorithm::shouldEnterDeepSleep(const PowerMetrics& metrics) const {
    return metrics.prb_utilization < config_.activation_threshold &&
           metrics.active_ues == 0;
}

bool DeepSleepAlgorithm::shouldExitDeepSleep(const PowerMetrics& metrics) const {
    // Check minimum sleep duration
    auto sleep_duration = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now() - sleep_start_time_);
    
    if (sleep_duration.count() < config_.min_sleep_duration) {
        return false;  // Need to stay in deep sleep longer
    }
    
    return metrics.prb_utilization > config_.deactivation_threshold ||
           metrics.active_ues > 0;
}

// =============================================================================
// PredictivePowerAlgorithm Implementation
// =============================================================================

std::vector<double> NeuralLayer::forward(const std::vector<double>& input) const {
    std::vector<double> output(biases.size());
    
    for (size_t i = 0; i < biases.size(); ++i) {
        double sum = biases[i];
        for (size_t j = 0; j < input.size() && j < weights[i].size(); ++j) {
            sum += input[j] * weights[i][j];
        }
        output[i] = sigmoid(sum);  // Use sigmoid for output layer
    }
    
    return output;
}

PredictivePowerAlgorithm::PredictivePowerAlgorithm(const Config& config)
    : config_(config)
    , last_confidence_(0.0)
    , last_prediction_(0.0)
    , total_estimated_savings_(0.0)
{
    initializeModel();
}

void PredictivePowerAlgorithm::initializeModel() {
    // Simple 2-layer network for traffic prediction
    // Input: 6 features, Hidden: 8 neurons, Output: 1 neuron
    
    std::random_device rd;
    std::mt19937 gen(42);  // Fixed seed for reproducibility
    std::normal_distribution<double> dist(0.0, 0.1);
    
    // Initialize hidden layer (8 neurons, 6 inputs)
    hidden_layer_.weights.resize(8);
    hidden_layer_.biases.resize(8);
    for (auto& neuron_weights : hidden_layer_.weights) {
        neuron_weights.resize(6);
        for (auto& w : neuron_weights) {
            w = dist(gen);
        }
    }
    for (auto& b : hidden_layer_.biases) {
        b = dist(gen);
    }
    
    // Initialize output layer (1 neuron, 8 inputs from hidden)
    output_layer_.weights.resize(1);
    output_layer_.biases.resize(1);
    output_layer_.weights[0].resize(8);
    for (auto& w : output_layer_.weights[0]) {
        w = dist(gen);
    }
    output_layer_.biases[0] = dist(gen);
}

std::vector<PowerSavingAction> PredictivePowerAlgorithm::evaluate(
    const GNodeBStatus& status,
    const PowerMetrics& metrics) {
    
    std::vector<PowerSavingAction> actions;
    
    if (!enabled_ || !config_.enabled) {
        return actions;
    }
    
    // Extract features
    auto features = extractFeatures(status);
    
    // Make prediction
    double predicted_load = predictLoad(features);
    last_prediction_ = predicted_load;
    
    // Calculate confidence based on historical accuracy
    // (simplified - in practice would track actual vs predicted)
    last_confidence_ = std::min(0.95, 0.5 + traffic_history_.size() * 0.0001);
    
    // Generate actions based on prediction
    if (last_confidence_ >= config_.confidence_threshold) {
        if (predicted_load < 0.2) {
            // Predict low load - prepare for power saving
            PowerSavingAction action;
            action.action_type = PowerSavingAction::ActionType::ENTER_LIGHT_SLEEP;
            action.power_reduction = status.current_metrics.total_power * 0.4;
            action.reason = "Predicted low load: " + 
                           std::to_string(static_cast<int>(predicted_load * 100)) + "%";
            action.execution_time = std::chrono::system_clock::now();
            actions.push_back(action);
            
            total_estimated_savings_ += action.power_reduction;
        } else if (predicted_load > 0.8 && 
                   status.current_state == PowerState::LIGHT_SLEEP) {
            // Predict high load - wake up early
            PowerSavingAction action;
            action.action_type = PowerSavingAction::ActionType::EXIT_LIGHT_SLEEP;
            action.reason = "Predicted high load, proactive wakeup";
            action.execution_time = std::chrono::system_clock::now();
            actions.push_back(action);
        }
    }
    
    return actions;
}

double PredictivePowerAlgorithm::predictLoad(const TrafficFeatures& features) const {
    // Normalize features to [0, 1]
    std::vector<double> input = {
        features.load_factor,
        features.hour_of_day / 24.0,
        features.day_of_week / 7.0,
        features.historical_avg_load,
        (features.trend_direction + 1.0) / 2.0,
        features.variability
    };
    
    // Forward pass through hidden layer
    std::vector<double> hidden(8);
    for (size_t i = 0; i < 8; ++i) {
        double sum = hidden_layer_.biases[i];
        for (size_t j = 0; j < input.size(); ++j) {
            sum += input[j] * hidden_layer_.weights[i][j];
        }
        hidden[i] = NeuralLayer::relu(sum);
    }
    
    // Forward pass through output layer
    double output = output_layer_.biases[0];
    for (size_t i = 0; i < hidden.size(); ++i) {
        output += hidden[i] * output_layer_.weights[0][i];
    }
    output = NeuralLayer::sigmoid(output);
    
    return output;
}

void PredictivePowerAlgorithm::train(const TrafficFeatures& features, 
                                      double actual_load) {
    if (!config_.adaptive_learning) return;
    
    // Simple gradient descent update (simplified)
    double predicted = predictLoad(features);
    double error = actual_load - predicted;
    
    // Update weights with learning rate
    double lr = config_.learning_rate;
    for (auto& neuron_weights : output_layer_.weights) {
        for (auto& w : neuron_weights) {
            w += lr * error * 0.1;  // Simplified gradient
        }
    }
}

PredictivePowerAlgorithm::TrafficFeatures PredictivePowerAlgorithm::extractFeatures(
    const GNodeBStatus& status) const {
    
    TrafficFeatures features;
    
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&time_t);
    
    features.load_factor = status.current_metrics.prb_utilization / 100.0;
    features.hour_of_day = tm.tm_hour;
    features.day_of_week = tm.tm_wday;
    features.historical_avg_load = calculateHistoricalAverage(tm.tm_hour, tm.tm_wday);
    features.trend_direction = calculateTrend();
    features.variability = calculateVariability();
    
    return features;
}

double PredictivePowerAlgorithm::calculateHistoricalAverage(
    uint8_t hour, uint8_t day) const {
    
    if (traffic_history_.empty()) {
        return 0.5;  // Default
    }
    
    double sum = 0.0;
    int count = 0;
    
    for (const auto& pattern : traffic_history_) {
        if (pattern.hour_of_day == hour && pattern.day_of_week == day) {
            sum += pattern.load_factor;
            count++;
        }
    }
    
    return count > 0 ? sum / count : 0.5;
}

double PredictivePowerAlgorithm::calculateTrend() const {
    if (traffic_history_.size() < 10) {
        return 0.0;
    }
    
    // Calculate linear regression slope
    size_t n = traffic_history_.size();
    double sum_x = 0, sum_y = 0, sum_xy = 0, sum_x2 = 0;
    
    size_t i = 0;
    for (const auto& pattern : traffic_history_) {
        double x = i++;
        double y = pattern.load_factor;
        sum_x += x;
        sum_y += y;
        sum_xy += x * y;
        sum_x2 += x * x;
    }
    
    double slope = (n * sum_xy - sum_x * sum_y) / 
                   (n * sum_x2 - sum_x * sum_x);
    
    // Normalize to [-1, 1]
    return std::max(-1.0, std::min(1.0, slope * 10));
}

double PredictivePowerAlgorithm::calculateVariability() const {
    if (traffic_history_.size() < 2) {
        return 0.0;
    }
    
    // Calculate standard deviation of recent load
    double sum = 0.0, sum2 = 0.0;
    size_t count = 0;
    
    for (auto it = traffic_history_.rbegin(); 
         it != traffic_history_.rend() && count < 60;  // Last 60 samples
         ++it, ++count) {
        sum += it->load_factor;
        sum2 += it->load_factor * it->load_factor;
    }
    
    double mean = sum / count;
    double variance = (sum2 / count) - (mean * mean);
    
    return std::sqrt(std::max(0.0, variance));
}

void PredictivePowerAlgorithm::addTrafficPattern(const TrafficPattern& pattern) {
    traffic_history_.push_back(pattern);
    
    while (traffic_history_.size() > MAX_HISTORY_SIZE) {
        traffic_history_.pop_front();
    }
}

PowerWatts PredictivePowerAlgorithm::getEstimatedSavings() const {
    return total_estimated_savings_;
}

bool PredictivePowerAlgorithm::isApplicable(const GNodeBStatus& status) const {
    return true;  // Always applicable
}

// =============================================================================
// PowerSavingAlgorithmManager Implementation
// =============================================================================

PowerSavingAlgorithmManager::PowerSavingAlgorithmManager() = default;

void PowerSavingAlgorithmManager::registerAlgorithm(
    std::shared_ptr<PowerSavingAlgorithm> algorithm,
    Priority priority) {
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    AlgorithmInfo info;
    info.algorithm = algorithm;
    info.priority = priority;
    info.enabled = true;
    
    algorithms_[algorithm->getName()] = info;
}

void PowerSavingAlgorithmManager::unregisterAlgorithm(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    algorithms_.erase(name);
}

std::vector<PowerSavingAction> PowerSavingAlgorithmManager::evaluateAll(
    const GNodeBStatus& status,
    const PowerMetrics& metrics) {
    
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<PowerSavingAction> all_actions;
    
    // Sort by priority (higher first)
    std::vector<std::pair<std::string, AlgorithmInfo>> sorted_algos(
        algorithms_.begin(), algorithms_.end());
    
    std::sort(sorted_algos.begin(), sorted_algos.end(),
        [](const auto& a, const auto& b) {
            return static_cast<uint8_t>(a.second.priority) > 
                   static_cast<uint8_t>(b.second.priority);
        });
    
    for (const auto& [name, info] : sorted_algos) {
        if (info.enabled && info.algorithm->isApplicable(status)) {
            auto actions = info.algorithm->evaluate(status, metrics);
            all_actions.insert(all_actions.end(), actions.begin(), actions.end());
        }
    }
    
    return resolveConflicts(all_actions);
}

std::vector<PowerSavingAction> PowerSavingAlgorithmManager::resolveConflicts(
    std::vector<PowerSavingAction>& actions) {
    
    std::vector<PowerSavingAction> resolved;
    
    for (auto& action : actions) {
        bool has_conflict = false;
        
        for (auto& existing : resolved) {
            if (actionsConflict(action, existing)) {
                has_conflict = true;
                // Replace with better action
                if (action.power_reduction > existing.power_reduction) {
                    existing = action;
                }
                break;
            }
        }
        
        if (!has_conflict) {
            resolved.push_back(action);
        }
    }
    
    return resolved;
}

PowerWatts PowerSavingAlgorithmManager::getTotalEstimatedSavings() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    PowerWatts total = 0.0;
    for (const auto& [name, info] : algorithms_) {
        if (info.enabled) {
            total += info.algorithm->getEstimatedSavings();
        }
    }
    return total;
}

void PowerSavingAlgorithmManager::setAlgorithmEnabled(
    const std::string& name, bool enabled) {
    
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = algorithms_.find(name);
    if (it != algorithms_.end()) {
        it->second.enabled = enabled;
        it->second.algorithm->setEnabled(enabled);
    }
}

std::shared_ptr<PowerSavingAlgorithm> PowerSavingAlgorithmManager::getAlgorithm(
    const std::string& name) const {
    
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = algorithms_.find(name);
    if (it != algorithms_.end()) {
        return it->second.algorithm;
    }
    return nullptr;
}

std::vector<PowerSavingAlgorithmManager::AlgorithmInfo> 
PowerSavingAlgorithmManager::getAllAlgorithms() const {
    
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<AlgorithmInfo> result;
    for (const auto& [name, info] : algorithms_) {
        result.push_back(info);
    }
    return result;
}

bool PowerSavingAlgorithmManager::actionsConflict(
    const PowerSavingAction& a, const PowerSavingAction& b) const {
    
    // Same target
    if (a.target_cell == b.target_cell && a.target_cell != 0) {
        return true;
    }
    if (a.target_carrier == b.target_carrier && a.target_carrier != 0) {
        return true;
    }
    
    // Opposite actions
    if ((a.action_type == PowerSavingAction::ActionType::ENTER_MICRO_SLEEP &&
         b.action_type == PowerSavingAction::ActionType::EXIT_MICRO_SLEEP) ||
        (a.action_type == PowerSavingAction::ActionType::EXIT_MICRO_SLEEP &&
         b.action_type == PowerSavingAction::ActionType::ENTER_MICRO_SLEEP)) {
        return true;
    }
    
    return false;
}

PowerSavingAction PowerSavingAlgorithmManager::selectBetterAction(
    const PowerSavingAction& a, const PowerSavingAction& b) const {
    
    // Prefer action with higher power reduction
    return (a.power_reduction > b.power_reduction) ? a : b;
}

} // namespace gnodeb
