/**
 * @file gnodeb_power_manager.cpp
 * @brief Implementation of Main Power Manager
 */

#include "gnodeb_power_manager.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>

namespace gnodeb {

GNodeBPowerManager::GNodeBPowerManager(const Config& config)
    : config_(config)
    , initialized_(false)
    , running_(false)
    , baseline_power_(0.0)
{
}

GNodeBPowerManager::~GNodeBPowerManager() {
    shutdown();
}

bool GNodeBPowerManager::initialize() {
    if (initialized_) return true;
    
    // Initialize gNodeB status
    gnb_status_.gnb_id = config_.gnb_id;
    gnb_status_.site_name = config_.site_name;
    gnb_status_.latitude = config_.latitude;
    gnb_status_.longitude = config_.longitude;
    gnb_status_.current_state = PowerState::ACTIVE_NORMAL;
    
    // Initialize state machine
    state_machine_ = std::make_unique<PowerStateMachine>();
    state_machine_->initialize(PowerState::ACTIVE_NORMAL);
    
    // Register state machine callbacks
    state_machine_->onTransition(
        [this](const TransitionContext& ctx) {
            onStateEnter(ctx.to_state, ctx);
            onStateExit(ctx.from_state, ctx);
        });
    
    // Initialize algorithm manager
    algorithm_manager_ = std::make_unique<PowerSavingAlgorithmManager>();
    initializeAlgorithms();
    
    // Initialize power monitor
    PowerMonitor::Config monitor_config;
    monitor_config.sample_interval_ms = config_.metrics_interval_ms;
    monitor_config.enable_logging = config_.enable_logging;
    power_monitor_ = std::make_unique<PowerMonitor>(monitor_config);
    
    // Initialize traffic monitor
    traffic_monitor_ = std::make_unique<TrafficMonitor>();
    
    // Calculate baseline power
    baseline_power_ = calculateBaselinePower();
    
    // Open log file
    if (config_.enable_logging && !config_.log_path.empty()) {
        log_file_.open(config_.log_path, std::ios::app);
    }
    
    initialized_ = true;
    log("GNodeB Power Manager initialized successfully");
    
    return true;
}

void GNodeBPowerManager::initializeAlgorithms() {
    // Register all power saving algorithms with appropriate priorities
    
    // Micro-sleep: High priority, fast response
    auto micro_sleep = std::make_shared<MicroSleepAlgorithm>();
    algorithm_manager_->registerAlgorithm(
        micro_sleep, PowerSavingAlgorithmManager::Priority::HIGH);
    
    // Symbol shutdown: High priority
    auto symbol_shutdown = std::make_shared<SymbolShutdownAlgorithm>();
    algorithm_manager_->registerAlgorithm(
        symbol_shutdown, PowerSavingAlgorithmManager::Priority::HIGH);
    
    // Cell dormancy: Normal priority
    auto cell_dormancy = std::make_shared<CellDormancyAlgorithm>();
    algorithm_manager_->registerAlgorithm(
        cell_dormancy, PowerSavingAlgorithmManager::Priority::NORMAL);
    
    // Carrier shutdown: Normal priority
    auto carrier_shutdown = std::make_shared<CarrierShutdownAlgorithm>();
    algorithm_manager_->registerAlgorithm(
        carrier_shutdown, PowerSavingAlgorithmManager::Priority::NORMAL);
    
    // Deep sleep: Low priority, major impact
    auto deep_sleep = std::make_shared<DeepSleepAlgorithm>();
    algorithm_manager_->registerAlgorithm(
        deep_sleep, PowerSavingAlgorithmManager::Priority::LOW);
    
    // Predictive algorithm: Critical priority for proactive management
    if (power_saving_config_.ai_optimization_enabled) {
        auto predictive = std::make_shared<PredictivePowerAlgorithm>();
        algorithm_manager_->registerAlgorithm(
            predictive, PowerSavingAlgorithmManager::Priority::CRITICAL);
    }
}

bool GNodeBPowerManager::start() {
    if (!initialized_) {
        if (!initialize()) return false;
    }
    
    if (running_) return true;
    
    running_ = true;
    
    // Start power monitor
    power_monitor_->start();
    
    // Start main processing thread
    main_thread_ = std::thread(&GNodeBPowerManager::mainLoop, this);
    
    // Start metrics thread
    metrics_thread_ = std::thread(&GNodeBPowerManager::metricsLoop, this);
    
    // Start event processing thread
    event_thread_ = std::thread(&GNodeBPowerManager::eventLoop, this);
    
    log("GNodeB Power Manager started");
    
    return true;
}

void GNodeBPowerManager::stop() {
    if (!running_) return;
    
    running_ = false;
    
    // Stop threads
    if (main_thread_.joinable()) main_thread_.join();
    if (metrics_thread_.joinable()) metrics_thread_.join();
    if (event_thread_.joinable()) event_thread_.join();
    
    // Stop power monitor
    power_monitor_->stop();
    
    log("GNodeB Power Manager stopped");
}

void GNodeBPowerManager::shutdown() {
    stop();
    
    if (log_file_.is_open()) {
        log_file_.close();
    }
    
    initialized_ = false;
}

void GNodeBPowerManager::mainLoop() {
    while (running_) {
        auto start = std::chrono::high_resolution_clock::now();
        
        // Evaluate power saving opportunities
        if (config_.auto_power_saving) {
            evaluatePowerSaving();
        }
        
        // Check for emergency wakeup
        if (shouldEmergencyWakeup()) {
            handleEmergencyWakeup();
        }
        
        // Sleep for remainder of interval
        auto elapsed = std::chrono::high_resolution_clock::now() - start;
        auto sleep_time = std::chrono::milliseconds(config_.evaluation_interval_ms) -
                          std::chrono::duration_cast<std::chrono::milliseconds>(elapsed);
        
        if (sleep_time.count() > 0) {
            std::this_thread::sleep_for(sleep_time);
        }
    }
}

void GNodeBPowerManager::metricsLoop() {
    while (running_) {
        updateMetrics();
        
        std::this_thread::sleep_for(
            std::chrono::milliseconds(config_.metrics_interval_ms));
    }
}

void GNodeBPowerManager::eventLoop() {
    while (running_) {
        Event event;
        if (event_queue_.pop(event, 1000)) {
            // Process event callbacks
            for (const auto& callback : event_callbacks_) {
                callback(event);
            }
        }
    }
}

void GNodeBPowerManager::evaluatePowerSaving() {
    if (!power_saving_config_.enabled) return;
    
    auto current_metrics = power_monitor_->getCurrentMetrics();
    auto status = getGNodeBStatus();
    
    // Evaluate all algorithms
    auto actions = algorithm_manager_->evaluateAll(status, current_metrics);
    
    // Execute recommended actions
    if (!actions.empty()) {
        executeActions(actions);
    }
}

void GNodeBPowerManager::executeActions(const std::vector<PowerSavingAction>& actions) {
    for (const auto& action : actions) {
        if (executeAction(action)) {
            // Record power saving
            power_monitor_->recordPowerSaving(
                action.power_reduction, action.duration);
            
            // Update statistics
            power_saving_stats_.average_power_reduction_w += action.power_reduction;
            power_saving_stats_.sleep_transitions++;
            
            // Emit event
            Event event;
            event.type = EventType::POWER_SAVING_ACTIVATED;
            event.timestamp = std::chrono::system_clock::now();
            event.description = "Power saving action: " + action.reason;
            event.details["action_type"] = std::to_string(
                static_cast<int>(action.action_type));
            event.details["power_saved"] = std::to_string(action.power_reduction);
            emitEvent(event);
            
            // Log action
            log("Executed power saving action: " + action.reason +
                " (saved: " + std::to_string(action.power_reduction) + "W)");
        }
    }
}

bool GNodeBPowerManager::executeAction(const PowerSavingAction& action) {
    TransitionResult result = TransitionResult::SUCCESS;
    
    switch (action.action_type) {
        case PowerSavingAction::ActionType::ENTER_MICRO_SLEEP:
            result = state_machine_->requestTransition(
                PowerState::MICRO_SLEEP, action.reason);
            break;
            
        case PowerSavingAction::ActionType::EXIT_MICRO_SLEEP:
            result = state_machine_->requestTransition(
                PowerState::ACTIVE_NORMAL, action.reason);
            break;
            
        case PowerSavingAction::ActionType::ENTER_LIGHT_SLEEP:
            result = state_machine_->requestTransition(
                PowerState::LIGHT_SLEEP, action.reason);
            break;
            
        case PowerSavingAction::ActionType::EXIT_LIGHT_SLEEP:
            result = state_machine_->requestTransition(
                PowerState::ACTIVE_NORMAL, action.reason);
            break;
            
        case PowerSavingAction::ActionType::ENTER_DEEP_SLEEP:
            result = state_machine_->requestTransition(
                PowerState::DEEP_SLEEP, action.reason);
            break;
            
        case PowerSavingAction::ActionType::EXIT_DEEP_SLEEP:
            result = state_machine_->requestTransition(
                PowerState::ACTIVE_NORMAL, action.reason);
            break;
            
        case PowerSavingAction::ActionType::SHUTDOWN_CELL:
            // Mark cell as dormant
            // In production, would interface with RRM
            break;
            
        case PowerSavingAction::ActionType::ACTIVATE_CELL:
            // Reactivate cell
            break;
            
        case PowerSavingAction::ActionType::SHUTDOWN_CARRIER:
            // Shutdown carrier component
            break;
            
        case PowerSavingAction::ActionType::ACTIVATE_CARRIER:
            // Reactivate carrier
            break;
            
        case PowerSavingAction::ActionType::REDUCE_TX_POWER:
            // Reduce transmission power
            break;
            
        case PowerSavingAction::ActionType::INCREASE_TX_POWER:
            // Increase transmission power
            break;
            
        case PowerSavingAction::ActionType::SYMBOL_SHUTDOWN:
            // Configure symbol shutdown pattern
            break;
            
        default:
            result = TransitionResult::INVALID_TRANSITION;
            break;
    }
    
    return result == TransitionResult::SUCCESS;
}

void GNodeBPowerManager::updateMetrics() {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    auto current_metrics = power_monitor_->getCurrentMetrics();
    metrics_history_.push_back(current_metrics);
    
    // Trim history
    while (metrics_history_.size() > MAX_METRICS_HISTORY) {
        metrics_history_.pop_front();
    }
    
    // Update gNodeB status
    gnb_status_.current_metrics = current_metrics;
    gnb_status_.current_state = state_machine_->getCurrentState();
}

void GNodeBPowerManager::onStateEnter(PowerState state, const TransitionContext& context) {
    // Update power saving statistics
    power_saving_stats_.time_per_state[state] = 
        state_machine_->getTotalTimeInState(state);
    
    // Emit state change event
    Event event;
    event.type = EventType::STATE_CHANGE;
    event.timestamp = std::chrono::system_clock::now();
    event.description = "Entered state: " + 
                        PowerStateMachine::stateToString(state);
    event.details["from_state"] = PowerStateMachine::stateToString(context.from_state);
    event.details["to_state"] = PowerStateMachine::stateToString(context.to_state);
    event.details["reason"] = context.trigger_reason;
    emitEvent(event);
    
    log("State transition: " + PowerStateMachine::stateToString(context.from_state) +
        " -> " + PowerStateMachine::stateToString(context.to_state));
}

void GNodeBPowerManager::onStateExit(PowerState state, const TransitionContext& context) {
    // Update time tracking
    power_saving_stats_.time_per_state[state] = 
        state_machine_->getTotalTimeInState(state);
}

void GNodeBPowerManager::emitEvent(const Event& event) {
    event_queue_.push(event);
}

void GNodeBPowerManager::log(const std::string& message) {
    if (!log_file_.is_open()) return;
    
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    
    log_file_ << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S")
              << " [" << PowerStateMachine::stateToString(
                     state_machine_->getCurrentState()) << "] "
              << message << std::endl;
}

// Configuration management
void GNodeBPowerManager::setPowerSavingConfig(const PowerSavingConfig& config) {
    power_saving_config_ = config;
}

PowerSavingConfig GNodeBPowerManager::getPowerSavingConfig() const {
    return power_saving_config_;
}

bool GNodeBPowerManager::loadConfig(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) return false;
    
    // Simple key-value config parsing
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        
        size_t pos = line.find('=');
        if (pos == std::string::npos) continue;
        
        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        
        // Trim whitespace
        key.erase(0, key.find_first_not_of(" \t"));
        key.erase(key.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t"));
        value.erase(value.find_last_not_of(" \t") + 1);
        
        // Parse known keys
        if (key == "enabled") {
            power_saving_config_.enabled = (value == "true");
        } else if (key == "target_power_reduction") {
            power_saving_config_.target_power_reduction = std::stoi(value);
        } else if (key == "micro_sleep_enabled") {
            power_saving_config_.micro_sleep_enabled = (value == "true");
        } else if (key == "deep_sleep_enabled") {
            power_saving_config_.deep_sleep_enabled = (value == "true");
        }
        // Add more config parsing as needed
    }
    
    return true;
}

bool GNodeBPowerManager::saveConfig(const std::string& filepath) const {
    std::ofstream file(filepath);
    if (!file.is_open()) return false;
    
    file << "# GNodeB Power Saving Configuration\n";
    file << "enabled=" << (power_saving_config_.enabled ? "true" : "false") << "\n";
    file << "target_power_reduction=" 
         << static_cast<int>(power_saving_config_.target_power_reduction) << "\n";
    file << "micro_sleep_enabled=" 
         << (power_saving_config_.micro_sleep_enabled ? "true" : "false") << "\n";
    file << "deep_sleep_enabled=" 
         << (power_saving_config_.deep_sleep_enabled ? "true" : "false") << "\n";
    
    return true;
}

void GNodeBPowerManager::setCellConfig(const std::vector<CellConfig>& cells) {
    gnb_status_.cells = cells;
}

void GNodeBPowerManager::setCarrierConfig(const std::vector<CarrierConfig>& carriers) {
    gnb_status_.carriers = carriers;
}

// Status and metrics
GNodeBPowerManager::ManagerStatus GNodeBPowerManager::getStatus() const {
    ManagerStatus status;
    status.initialized = initialized_;
    status.running = running_;
    status.current_state = state_machine_->getCurrentState();
    status.current_power = power_monitor_->getCurrentMetrics().total_power;
    status.baseline_power = baseline_power_;
    
    auto saved = power_monitor_->getEnergySaved();
    auto consumed = power_monitor_->getDailyEnergyConsumption();
    status.saved_power = saved;
    
    if (consumed > 0) {
        status.energy_savings_percent = 
            static_cast<uint8_t>((saved / consumed) * 100);
    }
    
    status.active_algorithms = algorithm_manager_->getAllAlgorithms().size();
    status.uptime = std::chrono::system_clock::now();  // Should track init time
    
    return status;
}

PowerMetrics GNodeBPowerManager::getPowerMetrics() const {
    return power_monitor_->getCurrentMetrics();
}

GNodeBStatus GNodeBPowerManager::getGNodeBStatus() const {
    GNodeBStatus status = gnb_status_;
    status.current_state = state_machine_->getCurrentState();
    status.previous_state = state_machine_->getPreviousState();
    status.current_metrics = power_monitor_->getCurrentMetrics();
    return status;
}

std::vector<PowerMetrics> GNodeBPowerManager::getHistoricalMetrics(
    std::chrono::system_clock::time_point start,
    std::chrono::system_clock::time_point end) const {
    
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    std::vector<PowerMetrics> result;
    for (const auto& metrics : metrics_history_) {
        if (metrics.timestamp >= start && metrics.timestamp <= end) {
            result.push_back(metrics);
        }
    }
    return result;
}

GNodeBPowerManager::PowerSavingStats GNodeBPowerManager::getPowerSavingStats() const {
    auto stats = power_saving_stats_;
    stats.total_energy_saved_kwh = power_monitor_->getEnergySaved();
    stats.time_per_state = state_machine_->getStatistics().time_per_state;
    return stats;
}

// Manual control
TransitionResult GNodeBPowerManager::requestPowerState(
    PowerState state, const std::string& reason) {
    
    return state_machine_->requestTransition(state, reason);
}

void GNodeBPowerManager::setPowerSavingEnabled(bool enabled) {
    power_saving_config_.enabled = enabled;
    
    Event event;
    event.type = EventType::CONFIG_CHANGED;
    event.timestamp = std::chrono::system_clock::now();
    event.description = enabled ? "Power saving enabled" : "Power saving disabled";
    emitEvent(event);
}

void GNodeBPowerManager::setAlgorithmEnabled(
    const std::string& algorithm_name, bool enabled) {
    
    algorithm_manager_->setAlgorithmEnabled(algorithm_name, enabled);
}

void GNodeBPowerManager::forceWakeup(const std::string& reason) {
    PowerState current = state_machine_->getCurrentState();
    
    if (current != PowerState::ACTIVE_NORMAL && 
        current != PowerState::ACTIVE_FULL) {
        
        state_machine_->forceTransition(PowerState::ACTIVE_NORMAL, reason);
        
        Event event;
        event.type = EventType::POWER_SAVING_DEACTIVATED;
        event.timestamp = std::chrono::system_clock::now();
        event.description = "Forced wakeup: " + reason;
        emitEvent(event);
    }
}

void GNodeBPowerManager::registerEventCallback(EventCallback callback) {
    event_callbacks_.push_back(callback);
}

void GNodeBPowerManager::notifyTrafficUpdate(
    uint32_t active_ues,
    double dl_throughput_mbps,
    double ul_throughput_mbps,
    uint32_t prb_used,
    uint32_t prb_total) {
    
    // Update traffic monitor
    traffic_monitor_->updateTrafficStats(
        active_ues, dl_throughput_mbps, ul_throughput_mbps,
        prb_used, prb_total);
    
    // Update power monitor load metrics
    Percentage prb_util = (prb_total > 0) ? 
        static_cast<Percentage>(prb_used * 100 / prb_total) : 0;
    
    power_monitor_->updateLoadMetrics(
        prb_util, 0, active_ues, dl_throughput_mbps + ul_throughput_mbps);
}

// Utility functions
PowerWatts GNodeBPowerManager::calculateBaselinePower() const {
    // Calculate baseline power based on configuration
    PowerWatts baseline = 0.0;
    
    // Base power: ~200W for baseband + control
    baseline += 200.0;
    
    // RF chain power: ~100W per 100MHz per cell
    for (const auto& cell : gnb_status_.cells) {
        if (cell.enabled) {
            double bw_factor = cell.bandwidth / 100000000.0;
            double antenna_factor = cell.num_tx_antennas / 4.0;
            baseline += 100.0 * bw_factor * antenna_factor;
        }
    }
    
    // Power amplifier overhead: ~50%
    baseline *= 1.5;
    
    return baseline;
}

bool GNodeBPowerManager::shouldEmergencyWakeup() const {
    auto metrics = power_monitor_->getCurrentMetrics();
    return metrics.prb_utilization > config_.emergency_wakeup_threshold;
}

void GNodeBPowerManager::handleEmergencyWakeup() {
    PowerState current = state_machine_->getCurrentState();
    
    if (current == PowerState::DEEP_SLEEP || 
        current == PowerState::LIGHT_SLEEP ||
        current == PowerState::MICRO_SLEEP) {
        
        forceWakeup("Emergency wakeup: load exceeded threshold");
        log("Emergency wakeup triggered");
    }
}

// Diagnostics
GNodeBPowerManager::DiagnosticResult GNodeBPowerManager::runDiagnostics() {
    DiagnosticResult result;
    result.passed = true;
    
    // Check power monitor
    if (!power_monitor_->isRunning()) {
        result.warnings.push_back("Power monitor not running");
    }
    
    // Check state machine
    auto state = state_machine_->getCurrentState();
    if (state == PowerState::SHUTDOWN) {
        result.warnings.push_back("System in shutdown state");
    }
    
    // Check algorithms
    auto algos = algorithm_manager_->getAllAlgorithms();
    size_t enabled_count = 0;
    for (const auto& info : algos) {
        if (info.enabled) enabled_count++;
    }
    
    if (enabled_count == 0) {
        result.warnings.push_back("No power saving algorithms enabled");
    }
    
    // Check metrics
    auto metrics = power_monitor_->getCurrentMetrics();
    result.metrics["current_power_w"] = metrics.total_power;
    result.metrics["prb_utilization"] = metrics.prb_utilization;
    result.metrics["active_ues"] = metrics.active_ues;
    
    // Check for anomalies
    if (metrics.total_power > baseline_power_ * 1.5) {
        result.warnings.push_back("Power consumption above expected range");
    }
    
    if (metrics.temperature > 70.0) {
        result.errors.push_back("Temperature critical");
        result.passed = false;
    }
    
    return result;
}

bool GNodeBPowerManager::exportData(const std::string& directory) const {
    // Export metrics
    std::string metrics_path = directory + "/metrics.csv";
    if (!power_monitor_->exportMetrics(metrics_path)) {
        return false;
    }
    
    // Export configuration
    std::string config_path = directory + "/config.txt";
    if (!saveConfig(config_path)) {
        return false;
    }
    
    return true;
}

std::string GNodeBPowerManager::getDebugInfo() const {
    std::stringstream ss;
    
    ss << "=== GNodeB Power Manager Debug Info ===\n";
    ss << "Initialized: " << (initialized_ ? "Yes" : "No") << "\n";
    ss << "Running: " << (running_ ? "Yes" : "No") << "\n";
    ss << "Current State: " << 
        PowerStateMachine::stateToString(state_machine_->getCurrentState()) << "\n";
    ss << "Baseline Power: " << baseline_power_ << " W\n";
    
    auto metrics = power_monitor_->getCurrentMetrics();
    ss << "Current Power: " << metrics.total_power << " W\n";
    ss << "PRB Utilization: " << static_cast<int>(metrics.prb_utilization) << "%\n";
    ss << "Active UEs: " << metrics.active_ues << "\n";
    ss << "Energy Consumed: " << metrics.energy_consumed_kwh << " kWh\n";
    ss << "Energy Saved: " << metrics.energy_saved_kwh << " kWh\n";
    
    ss << "\n=== Algorithms ===\n";
    auto algos = algorithm_manager_->getAllAlgorithms();
    for (const auto& info : algos) {
        ss << info.algorithm->getName() 
           << ": " << (info.enabled ? "Enabled" : "Disabled") 
           << " (Priority: " << static_cast<int>(info.priority) << ")\n";
    }
    
    return ss.str();
}

} // namespace gnodeb
