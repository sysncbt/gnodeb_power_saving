# 5G gNodeB Power Saving System - CMake Build Configuration
cmake_minimum_required(VERSION 3.14)
project(gnodeb_power_saving VERSION 1.0.0 LANGUAGES CXX)

# C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -DDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Source files
set(SOURCES
    src/gnodeb_power_manager.cpp
    src/power_state_machine.cpp
    src/power_saving_algorithms.cpp
    src/power_monitor.cpp
    src/main.cpp
)

# Header files
set(HEADERS
    include/gnodeb_types.hpp
    include/gnodeb_power_manager.hpp
    include/power_state_machine.hpp
    include/power_saving_algorithms.hpp
    include/power_monitor.hpp
)

# Create executable
add_executable(gnodeb_power_saving ${SOURCES} ${HEADERS})

# Threading support
find_package(Threads REQUIRED)
target_link_libraries(gnodeb_power_saving PRIVATE Threads::Threads)

# Optional: Enable sanitizers for debug builds
option(ENABLE_ASAN "Enable Address Sanitizer" OFF)
if(ENABLE_ASAN)
    target_compile_options(gnodeb_power_saving PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(gnodeb_power_saving PRIVATE -fsanitize=address)
endif()

# Optional: Enable code coverage
option(ENABLE_COVERAGE "Enable code coverage" OFF)
if(ENABLE_COVERAGE)
    target_compile_options(gnodeb_power_saving PRIVATE --coverage -fprofile-arcs -ftest-coverage)
    target_link_options(gnodeb_power_saving PRIVATE --coverage)
endif()

# Installation rules
install(TARGETS gnodeb_power_saving DESTINATION bin)
install(FILES ${HEADERS} DESTINATION include/gnodeb)

# Package configuration
include(GNUInstallDirs)

# Print build info
message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Install Prefix: ${CMAKE_INSTALL_PREFIX}")
