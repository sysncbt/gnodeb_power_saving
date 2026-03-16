/**
 * @file power_state_machine.cpp
 * @brief Implementation of Power State Machine
 */

#include "power_state_machine.hpp"
#include <algorithm>
#include <sstream>
#include <iomanip>

namespace gnodeb {

PowerStateMachine::PowerStateMachine()
    : current_state_(PowerState::ACTIVE_NORMAL)
    , previous_state_(PowerState::ACTIVE_NORMAL)
    , state_enter_time_(std::chrono::system_clock::now())
    , initialization_time_(std::chrono::system_clock::now())
{
    initializeDefaultTransitions();
    initializeDefaultLatencies();
}

PowerStateMachine::~PowerStateMachine() = default;

void PowerStateMachine::initializeDefaultTransitions() {
    // Define valid state transitions
    // From ACTIVE_FULL, can go to any lower power state
    allowed_transitions_[{PowerState::ACTIVE_FULL, PowerState::ACTIVE_NORMAL}] = true;
    allowed_transitions_[{PowerState::ACTIVE_FULL, PowerState::ACTIVE_LOW}] = true;
    allowed_transitions_[{PowerState::ACTIVE_FULL, PowerState::MICRO_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_FULL, PowerState::LIGHT_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_FULL, PowerState::DEEP_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_FULL, PowerState::SHUTDOWN}] = true;
    
    // From ACTIVE_NORMAL
    allowed_transitions_[{PowerState::ACTIVE_NORMAL, PowerState::ACTIVE_FULL}] = true;
    allowed_transitions_[{PowerState::ACTIVE_NORMAL, PowerState::ACTIVE_LOW}] = true;
    allowed_transitions_[{PowerState::ACTIVE_NORMAL, PowerState::MICRO_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_NORMAL, PowerState::LIGHT_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_NORMAL, PowerState::DEEP_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_NORMAL, PowerState::SHUTDOWN}] = true;
    
    // From ACTIVE_LOW
    allowed_transitions_[{PowerState::ACTIVE_LOW, PowerState::ACTIVE_FULL}] = true;
    allowed_transitions_[{PowerState::ACTIVE_LOW, PowerState::ACTIVE_NORMAL}] = true;
    allowed_transitions_[{PowerState::ACTIVE_LOW, PowerState::MICRO_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_LOW, PowerState::LIGHT_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_LOW, PowerState::DEEP_SLEEP}] = true;
    allowed_transitions_[{PowerState::ACTIVE_LOW, PowerState::SHUTDOWN}] = true;
    
    // From MICRO_SLEEP - can only wake up or go to LIGHT_SLEEP
    allowed_transitions_[{PowerState::MICRO_SLEEP, PowerState::ACTIVE_NORMAL}] = true;
    allowed_transitions_[{PowerState::MICRO_SLEEP, PowerState::ACTIVE_LOW}] = true;
    allowed_transitions_[{PowerState::MICRO_SLEEP, PowerState::LIGHT_SLEEP}] = true;
    
    // From LIGHT_SLEEP
    allowed_transitions_[{PowerState::LIGHT_SLEEP, PowerState::ACTIVE_NORMAL}] = true;
    allowed_transitions_[{PowerState::LIGHT_SLEEP, PowerState::ACTIVE_LOW}] = true;
    allowed_transitions_[{PowerState::LIGHT_SLEEP, PowerState::DEEP_SLEEP}] = true;
    allowed_transitions_[{PowerState::LIGHT_SLEEP, PowerState::SHUTDOWN}] = true;
    
    // From DEEP_SLEEP - can only wake up or shutdown
    allowed_transitions_[{PowerState::DEEP_SLEEP, PowerState::ACTIVE_NORMAL}] = true;
    allowed_transitions_[{PowerState::DEEP_SLEEP, PowerState::SHUTDOWN}] = true;
    
    // From SHUTDOWN - can only go to ACTIVE_NORMAL (full startup)
    allowed_transitions_[{PowerState::SHUTDOWN, PowerState::ACTIVE_NORMAL}] = true;
}

void PowerStateMachine::initializeDefaultLatencies() {
    // Transition latencies in milliseconds
    // Active state transitions are fast
    transition_latencies_[{PowerState::ACTIVE_FULL, PowerState::ACTIVE_NORMAL}] = 10;
    transition_latencies_[{PowerState::ACTIVE_NORMAL, PowerState::ACTIVE_LOW}] = 50;
    
    // Sleep entry latencies
    transition_latencies_[{PowerState::ACTIVE_NORMAL, PowerState::MICRO_SLEEP}] = 1;
    transition_latencies_[{PowerState::ACTIVE_NORMAL, PowerState::LIGHT_SLEEP}] = 100;
    transition_latencies_[{PowerState::ACTIVE_NORMAL, PowerState::DEEP_SLEEP}] = 1000;
    
    // Wake-up latencies (typically longer)
    transition_latencies_[{PowerState::MICRO_SLEEP, PowerState::ACTIVE_NORMAL}] = 5;
    transition_latencies_[{PowerState::LIGHT_SLEEP, PowerState::ACTIVE_NORMAL}] = 500;
    transition_latencies_[{PowerState::DEEP_SLEEP, PowerState::ACTIVE_NORMAL}] = 60000;  // 60 seconds
    
    // Shutdown/Startup
    transition_latencies_[{PowerState::ACTIVE_NORMAL, PowerState::SHUTDOWN}] = 5000;
    transition_latencies_[{PowerState::SHUTDOWN, PowerState::ACTIVE_NORMAL}] = 120000;  // 2 minutes
}

bool PowerStateMachine::initialize(PowerState initial_state) {
    current_state_ = initial_state;
    previous_state_ = initial_state;
    state_enter_time_ = std::chrono::system_clock::now();
    initialization_time_ = std::chrono::system_clock::now();
    
    // Reset statistics
    statistics_ = Statistics{};
    state_total_times_.clear();
    transition_history_.clear();
    
    return true;
}

PowerState PowerStateMachine::getCurrentState() const {
    return current_state_.load();
}

PowerState PowerStateMachine::getPreviousState() const {
    return previous_state_;
}

bool PowerStateMachine::isTransitionAllowed(PowerState from, PowerState to) const {
    if (from == to) {
        return true;  // Same state is always allowed (no-op)
    }
    
    auto key = std::make_pair(from, to);
    auto it = allowed_transitions_.find(key);
    if (it != allowed_transitions_.end()) {
        return it->second;
    }
    return false;
}

std::set<PowerState> PowerStateMachine::getAllowedTransitions() const {
    std::set<PowerState> allowed;
    PowerState current = current_state_.load();
    
    for (const auto& [key, is_allowed] : allowed_transitions_) {
        if (key.first == current && is_allowed) {
            allowed.insert(key.second);
        }
    }
    return allowed;
}

TimeMs PowerStateMachine::getTimeInCurrentState() const {
    auto now = std::chrono::system_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - state_enter_time_);
    return duration.count();
}

TimeMs PowerStateMachine::getTotalTimeInState(PowerState state) const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    auto it = state_total_times_.find(state);
    if (it != state_total_times_.end()) {
        // Add current time if this is the current state
        if (state == current_state_.load()) {
            return it->second + getTimeInCurrentState();
        }
        return it->second;
    }
    return 0;
}

uint32_t PowerStateMachine::getTransitionCount(PowerState state) const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    auto it = statistics_.visits_per_state.find(state);
    if (it != statistics_.visits_per_state.end()) {
        return it->second;
    }
    return 0;
}

TransitionResult PowerStateMachine::requestTransition(PowerState target_state, 
                                                       const std::string& reason) {
    PowerState current = current_state_.load();
    
    // Check if already in target state
    if (current == target_state) {
        return TransitionResult::ALREADY_IN_STATE;
    }
    
    // Check if transition is allowed
    if (!isTransitionAllowed(current, target_state)) {
        return TransitionResult::INVALID_TRANSITION;
    }
    
    // Check minimum state time
    auto min_time_it = min_state_times_.find(current);
    if (min_time_it != min_state_times_.end()) {
        if (getTimeInCurrentState() < min_time_it->second) {
            return TransitionResult::BLOCKED_BY_POLICY;
        }
    }
    
    // Prepare transition context
    TransitionContext context;
    context.from_state = current;
    context.to_state = target_state;
    context.trigger_reason = reason;
    context.transition_start_time = getTimeInCurrentState();
    
    // Execute transition
    auto start_time = std::chrono::high_resolution_clock::now();
    
    // Exit current state
    executeStateExit(current, context);
    
    // Update state
    previous_state_ = current;
    current_state_ = target_state;
    state_enter_time_ = std::chrono::system_clock::now();
    
    // Enter new state
    executeStateEnter(target_state, context);
    
    // Calculate actual transition time
    auto end_time = std::chrono::high_resolution_clock::now();
    auto transition_duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        end_time - start_time);
    context.actual_transition_time = transition_duration.count();
    context.result = TransitionResult::SUCCESS;
    
    // Record transition
    recordTransition(context);
    
    // Execute callbacks
    executeTransitionCallbacks(context);
    
    return TransitionResult::SUCCESS;
}

void PowerStateMachine::executeStateEnter(PowerState state, const TransitionContext& context) {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    
    // Update statistics
    statistics_.visits_per_state[state]++;
    
    // Execute registered callbacks
    auto it = enter_callbacks_.find(state);
    if (it != enter_callbacks_.end()) {
        for (const auto& callback : it->second) {
            callback(state, context);
        }
    }
}

void PowerStateMachine::executeStateExit(PowerState state, const TransitionContext& context) {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    
    // Update time in state
    auto time_in_state = getTimeInCurrentState();
    state_total_times_[state] += time_in_state;
    
    // Execute registered callbacks
    auto it = exit_callbacks_.find(state);
    if (it != exit_callbacks_.end()) {
        for (const auto& callback : it->second) {
            callback(state, context);
        }
    }
}

void PowerStateMachine::executeTransitionCallbacks(const TransitionContext& context) {
    for (const auto& callback : transition_callbacks_) {
        callback(context);
    }
}

void PowerStateMachine::recordTransition(const TransitionContext& context) {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    
    // Update statistics
    statistics_.total_transitions++;
    if (context.result == TransitionResult::SUCCESS) {
        statistics_.successful_transitions++;
    } else {
        statistics_.failed_transitions++;
    }
    
    // Update average transition time
    double current_avg = statistics_.average_transition_time;
    size_t count = statistics_.successful_transitions;
    statistics_.average_transition_time = 
        (current_avg * (count - 1) + context.actual_transition_time) / count;
    
    // Add to history
    transition_history_.push_back(context);
    if (transition_history_.size() > MAX_HISTORY_SIZE) {
        transition_history_.pop_front();
    }
}

void PowerStateMachine::onStateEnter(PowerState state, StateEnterCallback callback) {
    enter_callbacks_[state].push_back(callback);
}

void PowerStateMachine::onStateExit(PowerState state, StateExitCallback callback) {
    exit_callbacks_[state].push_back(callback);
}

void PowerStateMachine::onTransition(TransitionCallback callback) {
    transition_callbacks_.push_back(callback);
}

void PowerStateMachine::setMinStateTime(PowerState state, TimeMs min_time_ms) {
    min_state_times_[state] = min_time_ms;
}

void PowerStateMachine::setMaxStateTime(PowerState state, TimeMs max_time_ms) {
    max_state_times_[state] = max_time_ms;
}

void PowerStateMachine::setTransitionAllowed(PowerState from, PowerState to, bool allowed) {
    allowed_transitions_[std::make_pair(from, to)] = allowed;
}

TimeMs PowerStateMachine::getTransitionLatency(PowerState from, PowerState to) const {
    auto key = std::make_pair(from, to);
    auto it = transition_latencies_.find(key);
    if (it != transition_latencies_.end()) {
        return it->second;
    }
    return 100;  // Default 100ms
}

TransitionResult PowerStateMachine::forceTransition(PowerState target_state,
                                                     const std::string& reason) {
    PowerState current = current_state_.load();
    
    if (current == target_state) {
        return TransitionResult::ALREADY_IN_STATE;
    }
    
    // Prepare context
    TransitionContext context;
    context.from_state = current;
    context.to_state = target_state;
    context.trigger_reason = "[FORCED] " + reason;
    context.transition_start_time = getTimeInCurrentState();
    
    // Execute transition without validation
    if (current != PowerState::TRANSITIONING) {
        executeStateExit(current, context);
    }
    
    previous_state_ = current;
    current_state_ = target_state;
    state_enter_time_ = std::chrono::system_clock::now();
    
    executeStateEnter(target_state, context);
    
    context.actual_transition_time = 0;
    context.result = TransitionResult::SUCCESS;
    
    recordTransition(context);
    executeTransitionCallbacks(context);
    
    return TransitionResult::SUCCESS;
}

PowerStateMachine::Statistics PowerStateMachine::getStatistics() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    Statistics stats = statistics_;
    stats.time_per_state = state_total_times_;
    return stats;
}

void PowerStateMachine::resetStatistics() {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    statistics_ = Statistics{};
    state_total_times_.clear();
}

std::string PowerStateMachine::stateToString(PowerState state) {
    switch (state) {
        case PowerState::ACTIVE_FULL:    return "ACTIVE_FULL";
        case PowerState::ACTIVE_NORMAL:  return "ACTIVE_NORMAL";
        case PowerState::ACTIVE_LOW:     return "ACTIVE_LOW";
        case PowerState::MICRO_SLEEP:    return "MICRO_SLEEP";
        case PowerState::LIGHT_SLEEP:    return "LIGHT_SLEEP";
        case PowerState::DEEP_SLEEP:     return "DEEP_SLEEP";
        case PowerState::SHUTDOWN:       return "SHUTDOWN";
        case PowerState::TRANSITIONING:  return "TRANSITIONING";
        default:                         return "UNKNOWN";
    }
}

PowerState PowerStateMachine::stringToState(const std::string& str) {
    if (str == "ACTIVE_FULL")    return PowerState::ACTIVE_FULL;
    if (str == "ACTIVE_NORMAL")  return PowerState::ACTIVE_NORMAL;
    if (str == "ACTIVE_LOW")     return PowerState::ACTIVE_LOW;
    if (str == "MICRO_SLEEP")    return PowerState::MICRO_SLEEP;
    if (str == "LIGHT_SLEEP")    return PowerState::LIGHT_SLEEP;
    if (str == "DEEP_SLEEP")     return PowerState::DEEP_SLEEP;
    if (str == "SHUTDOWN")       return PowerState::SHUTDOWN;
    if (str == "TRANSITIONING")  return PowerState::TRANSITIONING;
    return PowerState::ACTIVE_NORMAL;
}

} // namespace gnodeb
