# 5G gNodeB Power Saving System

A comprehensive C++ implementation of power saving algorithms for 5G gNodeB (gNB) base stations.

## Features

- **Multiple Power Saving Algorithms**
  - Micro-Sleep (5-15% power savings)
  - Symbol Shutdown (3-10% power savings)
  - Cell Dormancy (15-30% power savings)
  - Carrier Shutdown (10-25% power savings)
  - Deep Sleep (60-90% power savings)
  - AI-based Predictive Power Management

- **Power State Machine**
  - 7 power states with validated transitions
  - Configurable timing constraints
  - Callback system for state notifications

- **Real-time Monitoring**
  - Power consumption measurement
  - Traffic pattern analysis
  - Alert generation for anomalies

## Project Structure

```
gnodeb_power_saving/
├── CMakeLists.txt              # Build configuration
├── config/
│   └── power_saving.conf       # Configuration file
├── include/
│   ├── gnodeb_types.hpp        # Core type definitions
│   ├── gnodeb_power_manager.hpp
│   ├── power_state_machine.hpp
│   ├── power_saving_algorithms.hpp
│   └── power_monitor.hpp
├── src/
│   ├── main.cpp                # Entry point
│   ├── gnodeb_power_manager.cpp
│   ├── power_state_machine.cpp
│   ├── power_saving_algorithms.cpp
│   └── power_monitor.cpp
└── docs/
    └── 5G_gNodeB_Power_Saving_Design_Document.pdf
```

## Build Instructions

```bash
mkdir build && cd build
cmake ..
make
./gnodeb_power_saving
```

## Requirements

- C++17 compatible compiler
- CMake 3.14+
- POSIX threads

## Expected Power Savings

| Traffic Load | Expected Savings |
|--------------|------------------|
| 0-10%        | 60-80%           |
| 10-20%       | 35-55%           |
| 20-40%       | 20-35%           |
| 40-60%       | 10-20%           |
| 60-80%       | 5-10%            |

## License

MIT License

## Author

5G Power Management Team
