/**
 * @file main.cpp
 * @brief 5G gNodeB Power Saving System - Main Entry Point
 * 
 * Demonstrates the usage of the gNodeB power saving system
 * with simulated traffic patterns.
 * 
 * @author 5G Power Management Team
 * @version 1.0.0
 */

#include "gnodeb_power_manager.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <signal.h>
#include <cstring>

using namespace gnodeb;

// Global pointer for signal handling
GNodeBPowerManager* g_manager = nullptr;

void signalHandler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down...\n";
    if (g_manager) {
        g_manager->stop();
    }
    exit(0);
}

/**
 * @brief Simulate traffic patterns for demonstration
 */
void simulateTraffic(GNodeBPowerManager& manager, int duration_seconds) {
    std::cout << "\n=== Simulating Traffic Patterns ===\n";
    
    for (int sec = 0; sec < duration_seconds; ++sec) {
        // Simulate varying traffic load
        double time_factor = (sec % 60) / 60.0;  // Cycle every minute
        
        // Traffic pattern: low -> high -> low
        double load_pattern = std::sin(time_factor * 3.14159 * 2) * 0.5 + 0.5;
        
        // Add some randomness
        load_pattern += (std::rand() % 20 - 10) / 100.0;
        load_pattern = std::max(0.0, std::min(1.0, load_pattern));
        
        // Calculate metrics based on load
        uint32_t prb_total = 273;  // 100MHz at 30kHz SCS
        uint32_t prb_used = static_cast<uint32_t>(prb_total * load_pattern);
        uint32_t active_ues = static_cast<uint32_t>(load_pattern * 100);
        double dl_throughput = load_pattern * 1000.0;  // Up to 1 Gbps
        double ul_throughput = load_pattern * 200.0;   // Up to 200 Mbps
        
        // Notify manager of traffic update
        manager.notifyTrafficUpdate(
            active_ues, dl_throughput, ul_throughput, prb_used, prb_total);
        
        // Print status every 10 seconds
        if (sec % 10 == 0) {
            auto status = manager.getStatus();
            auto metrics = manager.getPowerMetrics();
            
            std::cout << "[" << sec << "s] "
                      << "State: " << PowerStateMachine::stateToString(status.current_state)
                      << " | Power: " << std::fixed << std::setprecision(1) 
                      << status.current_power << "W"
                      << " | Load: " << std::setprecision(0) 
                      << (load_pattern * 100) << "%"
                      << " | UEs: " << active_ues
                      << " | Saved: " << std::setprecision(2)
                      << metrics.energy_saved_kwh << " kWh\n";
        }
        
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

/**
 * @brief Print system configuration
 */
void printConfiguration(const PowerSavingConfig& config) {
    std::cout << "\n=== Power Saving Configuration ===\n";
    std::cout << "Enabled: " << (config.enabled ? "Yes" : "No") << "\n";
    std::cout << "Target Power Reduction: " 
              << static_cast<int>(config.target_power_reduction) << "%\n";
    std::cout << "\nFeature Toggles:\n";
    std::cout << "  Micro-Sleep: " << (config.micro_sleep_enabled ? "Enabled" : "Disabled") << "\n";
    std::cout << "  Symbol Shutdown: " << (config.symbol_shutdown_enabled ? "Enabled" : "Disabled") << "\n";
    std::cout << "  Cell Dormancy: " << (config.cell_dormancy_enabled ? "Enabled" : "Disabled") << "\n";
    std::cout << "  Carrier Shutdown: " << (config.carrier_shutdown_enabled ? "Enabled" : "Disabled") << "\n";
    std::cout << "  Deep Sleep: " << (config.deep_sleep_enabled ? "Enabled" : "Disabled") << "\n";
    std::cout << "  AI Optimization: " << (config.ai_optimization_enabled ? "Enabled" : "Disabled") << "\n";
    std::cout << "  Predictive Sleep: " << (config.predictive_sleep_enabled ? "Enabled" : "Disabled") << "\n";
}

/**
 * @brief Print power saving statistics
 */
void printStatistics(const GNodeBPowerManager& manager) {
    auto stats = manager.getPowerSavingStats();
    
    std::cout << "\n=== Power Saving Statistics ===\n";
    std::cout << "Total Energy Saved: " << std::fixed << std::setprecision(3)
              << stats.total_energy_saved_kwh << " kWh\n";
    std::cout << "Average Power Reduction: " << std::setprecision(1)
              << stats.average_power_reduction_w << " W\n";
    std::cout << "Sleep Transitions: " << stats.sleep_transitions << "\n";
    
    std::cout << "\nTime per State:\n";
    for (const auto& [state, time] : stats.time_per_state) {
        double hours = time / (1000.0 * 3600.0);
        std::cout << "  " << PowerStateMachine::stateToString(state)
                  << ": " << std::setprecision(2) << hours << " hours\n";
    }
}

/**
 * @brief Print available power saving algorithms
 */
void printAlgorithms(const GNodeBPowerManager& manager) {
    std::cout << "\n=== Registered Algorithms ===\n";
    
    // We need access to the algorithm manager, which is private
    // For demo purposes, we'll list the known algorithms
    std::vector<std::string> algorithms = {
        "MicroSleepAlgorithm",
        "SymbolShutdownAlgorithm", 
        "CellDormancyAlgorithm",
        "CarrierShutdownAlgorithm",
        "DeepSleepAlgorithm",
        "PredictivePowerAlgorithm"
    };
    
    for (const auto& name : algorithms) {
        std::cout << "  - " << name << "\n";
    }
}

/**
 * @brief Demonstration of power saving scenarios
 */
void demonstrateScenarios(GNodeBPowerManager& manager) {
    std::cout << "\n=== Power Saving Scenarios ===\n";
    
    // Scenario 1: Low traffic
    std::cout << "\n1. Low Traffic Scenario (10% load):\n";
    manager.notifyTrafficUpdate(5, 50.0, 10.0, 27, 273);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    auto metrics = manager.getPowerMetrics();
    std::cout << "   PRB Utilization: " << static_cast<int>(metrics.prb_utilization) << "%\n";
    std::cout << "   Expected: Power saving algorithms should activate\n";
    
    // Scenario 2: High traffic
    std::cout << "\n2. High Traffic Scenario (80% load):\n";
    manager.notifyTrafficUpdate(80, 800.0, 160.0, 218, 273);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    metrics = manager.getPowerMetrics();
    std::cout << "   PRB Utilization: " << static_cast<int>(metrics.prb_utilization) << "%\n";
    std::cout << "   Expected: System should be in active mode\n";
    
    // Scenario 3: Burst traffic
    std::cout << "\n3. Burst Traffic Scenario:\n";
    for (int i = 0; i < 5; ++i) {
        uint32_t load = (i % 2 == 0) ? 90 : 10;  // Alternate high/low
        manager.notifyTrafficUpdate(load, load * 10.0, load * 2.0, 
                                   273 * load / 100, 273);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::cout << "   Expected: Adaptive response to traffic bursts\n";
}

/**
 * @brief Run diagnostic tests
 */
void runDiagnostics(GNodeBPowerManager& manager) {
    std::cout << "\n=== Running Diagnostics ===\n";
    
    auto result = manager.runDiagnostics();
    
    if (result.passed) {
        std::cout << "Status: PASSED\n";
    } else {
        std::cout << "Status: FAILED\n";
    }
    
    if (!result.warnings.empty()) {
        std::cout << "\nWarnings:\n";
        for (const auto& warning : result.warnings) {
            std::cout << "  - " << warning << "\n";
        }
    }
    
    if (!result.errors.empty()) {
        std::cout << "\nErrors:\n";
        for (const auto& error : result.errors) {
            std::cout << "  - " << error << "\n";
        }
    }
    
    std::cout << "\nMetrics:\n";
    for (const auto& [name, value] : result.metrics) {
        std::cout << "  " << name << ": " << std::fixed << std::setprecision(2) 
                  << value << "\n";
    }
}

/**
 * @brief Main entry point
 */
int main(int argc, char* argv[]) {
    std::cout << "==========================================\n";
    std::cout << "   5G gNodeB Power Saving System v1.0\n";
    std::cout << "==========================================\n";
    
    // Set up signal handling
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    // Configure the power manager
    GNodeBPowerManager::Config config;
    config.gnb_id = "GNB001";
    config.site_name = "Demo Site";
    config.latitude = 40.7128;
    config.longitude = -74.0060;
    config.auto_power_saving = true;
    config.evaluation_interval_ms = 1000;
    config.enable_logging = true;
    config.log_path = "/tmp/gnodeb_power.log";
    
    // Create the power manager
    GNodeBPowerManager manager(config);
    g_manager = &manager;
    
    // Configure cells
    std::vector<CellConfig> cells;
    CellConfig cell1;
    cell1.cell_id = 1;
    cell1.frequency = 3500000000ULL;  // 3.5 GHz
    cell1.bandwidth = 100000000;       // 100 MHz
    cell1.numerology = 1;              // 30 kHz SCS
    cell1.num_tx_antennas = 4;
    cell1.num_rx_antennas = 4;
    cells.push_back(cell1);
    
    CellConfig cell2;
    cell2.cell_id = 2;
    cell2.frequency = 3600000000ULL;
    cell2.bandwidth = 100000000;
    cell2.numerology = 1;
    cell2.num_tx_antennas = 4;
    cell2.num_rx_antennas = 4;
    cells.push_back(cell2);
    
    manager.setCellConfig(cells);
    
    // Configure carriers
    std::vector<CarrierConfig> carriers;
    CarrierConfig carrier1;
    carrier1.carrier_id = 0;
    carrier1.center_frequency = 3500000000ULL;
    carrier1.bandwidth = 100000000;
    carrier1.power_save_eligible = false;  // Primary carrier
    carriers.push_back(carrier1);
    
    CarrierConfig carrier2;
    carrier2.carrier_id = 1;
    carrier2.center_frequency = 3600000000ULL;
    carrier2.bandwidth = 100000000;
    carrier2.power_save_eligible = true;   // Secondary carrier
    carriers.push_back(carrier2);
    
    manager.setCarrierConfig(carriers);
    
    // Set power saving configuration
    PowerSavingConfig ps_config;
    ps_config.enabled = true;
    ps_config.target_power_reduction = 25;
    ps_config.micro_sleep_enabled = true;
    ps_config.deep_sleep_enabled = true;
    ps_config.ai_optimization_enabled = true;
    manager.setPowerSavingConfig(ps_config);
    
    // Print configuration
    printConfiguration(ps_config);
    printAlgorithms(manager);
    
    // Initialize the manager
    std::cout << "\nInitializing power manager...\n";
    if (!manager.initialize()) {
        std::cerr << "Failed to initialize power manager!\n";
        return 1;
    }
    std::cout << "Power manager initialized successfully.\n";
    
    // Run diagnostics before starting
    runDiagnostics(manager);
    
    // Start the manager
    std::cout << "\nStarting power manager...\n";
    if (!manager.start()) {
        std::cerr << "Failed to start power manager!\n";
        return 1;
    }
    std::cout << "Power manager started successfully.\n";
    
    // Register event callback
    manager.registerEventCallback([](const GNodeBPowerManager::Event& event) {
        auto time_t = std::chrono::system_clock::to_time_t(event.timestamp);
        std::cout << "[EVENT] " << std::put_time(std::localtime(&time_t), "%H:%M:%S")
                  << " - " << event.description << "\n";
    });
    
    // Demonstrate scenarios
    demonstrateScenarios(manager);
    
    // Simulate traffic for a period
    int simulation_duration = 60;  // seconds
    if (argc > 1) {
        simulation_duration = std::atoi(argv[1]);
    }
    
    simulateTraffic(manager, simulation_duration);
    
    // Print final statistics
    printStatistics(manager);
    
    // Run final diagnostics
    runDiagnostics(manager);
    
    // Print debug info
    std::cout << "\n" << manager.getDebugInfo() << "\n";
    
    // Shutdown
    std::cout << "\nShutting down...\n";
    manager.shutdown();
    g_manager = nullptr;
    
    std::cout << "Power manager shutdown complete.\n";
    std::cout << "\n==========================================\n";
    std::cout << "          Simulation Complete\n";
    std::cout << "==========================================\n";
    
    return 0;
}
