/**
 * @file power_state_machine.hpp
 * @brief 5G gNodeB Power Saving System - Power State Machine
 * 
 * Implements the state machine for managing gNodeB power states
 * including transitions between active modes and various sleep states.
 * 
 * @author 5G Power Management Team
 * @version 1.0.0
 */

#ifndef POWER_STATE_MACHINE_HPP
#define POWER_STATE_MACHINE_HPP

#include "gnodeb_types.hpp"
#include <functional>
#include <map>
#include <set>

namespace gnodeb {

/**
 * @brief State transition result codes
 */
enum class TransitionResult : uint8_t {
    SUCCESS = 0,
    INVALID_TRANSITION,
    BLOCKED_BY_TRAFFIC,
    BLOCKED_BY_POLICY,
    TIMEOUT,
    HARDWARE_ERROR,
    ALREADY_IN_STATE
};

/**
 * @brief State transition context
 */
struct TransitionContext {
    PowerState from_state;
    PowerState to_state;
    std::string trigger_reason;
    TimeMs transition_start_time;
    TimeMs actual_transition_time;
    TransitionResult result;
    PowerWatts power_delta;
    
    TransitionContext()
        : from_state(PowerState::ACTIVE_NORMAL)
        , to_state(PowerState::ACTIVE_NORMAL)
        , trigger_reason("")
        , transition_start_time(0)
        , actual_transition_time(0)
        , result(TransitionResult::SUCCESS)
        , power_delta(0.0)
    {}
};

/**
 * @brief Callback types for state machine events
 */
using StateEnterCallback = std::function<void(PowerState, const TransitionContext&)>;
using StateExitCallback = std::function<void(PowerState, const TransitionContext&)>;
using TransitionCallback = std::function<void(const TransitionContext&)>;

/**
 * @brief Power State Machine for gNodeB
 * 
 * Manages power state transitions with validation, callbacks,
 * and timing constraints specific to 5G gNodeB operations.
 */
class PowerStateMachine {
public:
    /**
     * @brief Constructor
     */
    PowerStateMachine();
    
    /**
     * @brief Destructor
     */
    ~PowerStateMachine();
    
    /**
     * @brief Initialize the state machine
     * @param initial_state The initial power state
     * @return true if initialization successful
     */
    bool initialize(PowerState initial_state = PowerState::ACTIVE_NORMAL);
    
    /**
     * @brief Get current power state
     * @return Current PowerState
     */
    PowerState getCurrentState() const;
    
    /**
     * @brief Get previous power state
     * @return Previous PowerState
     */
    PowerState getPreviousState() const;
    
    /**
     * @brief Request transition to a new state
     * @param target_state The desired target state
     * @param reason Reason for the transition
     * @return TransitionResult indicating success or failure
     */
    TransitionResult requestTransition(PowerState target_state, const std::string& reason);
    
    /**
     * @brief Check if transition is allowed
     * @param from Source state
     * @param to Target state
     * @return true if transition is valid
     */
    bool isTransitionAllowed(PowerState from, PowerState to) const;
    
    /**
     * @brief Get allowed transitions from current state
     * @return Set of allowed target states
     */
    std::set<PowerState> getAllowedTransitions() const;
    
    /**
     * @brief Get time spent in current state
     * @return Time in milliseconds
     */
    TimeMs getTimeInCurrentState() const;
    
    /**
     * @brief Get total time spent in a specific state
     * @param state The power state to query
     * @return Total time in milliseconds
     */
    TimeMs getTotalTimeInState(PowerState state) const;
    
    /**
     * @brief Get number of transitions to a specific state
     * @param state The power state to query
     * @return Number of transitions
     */
    uint32_t getTransitionCount(PowerState state) const;
    
    /**
     * @brief Register callback for state entry
     * @param state The state to watch
     * @param callback Function to call when entering state
     */
    void onStateEnter(PowerState state, StateEnterCallback callback);
    
    /**
     * @brief Register callback for state exit
     * @param state The state to watch
     * @param callback Function to call when exiting state
     */
    void onStateExit(PowerState state, StateExitCallback callback);
    
    /**
     * @brief Register callback for any transition
     * @param callback Function to call on any transition
     */
    void onTransition(TransitionCallback callback);
    
    /**
     * @brief Set minimum time that must be spent in a state
     * @param state The power state
     * @param min_time_ms Minimum time in milliseconds
     */
    void setMinStateTime(PowerState state, TimeMs min_time_ms);
    
    /**
     * @brief Set maximum time allowed in a state
     * @param state The power state
     * @param max_time_ms Maximum time in milliseconds (0 = no limit)
     */
    void setMaxStateTime(PowerState state, TimeMs max_time_ms);
    
    /**
     * @brief Enable/disable a specific transition
     * @param from Source state
     * @param to Target state
     * @param allowed Whether the transition is allowed
     */
    void setTransitionAllowed(PowerState from, PowerState to, bool allowed);
    
    /**
     * @brief Get transition latency between states
     * @param from Source state
     * @param to Target state
     * @return Expected transition time in milliseconds
     */
    TimeMs getTransitionLatency(PowerState from, PowerState to) const;
    
    /**
     * @brief Force immediate state change (emergency use only)
     * @param target_state The target state
     * @param reason Reason for forced transition
     * @return TransitionResult
     */
    TransitionResult forceTransition(PowerState target_state, const std::string& reason);
    
    /**
     * @brief Get state machine statistics
     */
    struct Statistics {
        uint32_t total_transitions;
        uint32_t successful_transitions;
        uint32_t failed_transitions;
        TimeMs average_transition_time;
        std::map<PowerState, TimeMs> time_per_state;
        std::map<PowerState, uint32_t> visits_per_state;
    };
    
    Statistics getStatistics() const;
    
    /**
     * @brief Reset statistics
     */
    void resetStatistics();
    
    /**
     * @brief Convert PowerState to string
     */
    static std::string stateToString(PowerState state);
    
    /**
     * @brief Convert string to PowerState
     */
    static PowerState stringToState(const std::string& str);

private:
    // Current state
    std::atomic<PowerState> current_state_;
    PowerState previous_state_;
    std::chrono::system_clock::time_point state_enter_time_;
    
    // Transition rules
    std::map<std::pair<PowerState, PowerState>, bool> allowed_transitions_;
    std::map<PowerState, TimeMs> min_state_times_;
    std::map<PowerState, TimeMs> max_state_times_;
    std::map<std::pair<PowerState, PowerState>, TimeMs> transition_latencies_;
    
    // Callbacks
    std::map<PowerState, std::vector<StateEnterCallback>> enter_callbacks_;
    std::map<PowerState, std::vector<StateExitCallback>> exit_callbacks_;
    std::vector<TransitionCallback> transition_callbacks_;
    
    // Statistics
    mutable std::mutex stats_mutex_;
    Statistics statistics_;
    std::map<PowerState, TimeMs> state_total_times_;
    std::chrono::system_clock::time_point initialization_time_;
    
    // Transition history
    std::deque<TransitionContext> transition_history_;
    static constexpr size_t MAX_HISTORY_SIZE = 100;
    
    // Helper methods
    void executeStateEnter(PowerState state, const TransitionContext& context);
    void executeStateExit(PowerState state, const TransitionContext& context);
    void executeTransitionCallbacks(const TransitionContext& context);
    void recordTransition(const TransitionContext& context);
    void initializeDefaultTransitions();
    void initializeDefaultLatencies();
};

} // namespace gnodeb

#endif // POWER_STATE_MACHINE_HPP
