# Console simulation of example1 (Windows console or POSIX terminal) with the PSAL from targets/sim/psal.

cmake_minimum_required(VERSION 3.28)
project(example1_sim LANGUAGES CXX)

include(../../../cmake/Warnings.cmake)

# Single target - no platform split for the simulation.
add_executable(example1_sim)
set(PROJECT_COMMON example1_sim)
target_compile_features(${PROJECT_COMMON} PUBLIC cxx_std_17)
set_target_properties(${PROJECT_COMMON} PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(${PROJECT_COMMON} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..        # config-root: #include "config/ScopeId.h" resolves here
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../targets/sim
)
gnd_set_warnings(${PROJECT_COMMON})

# Submodules (gnd + minerva only; no hardware drivers)
add_subdirectory(../../../extern/gnd gnd)
add_subdirectory(../../../extern/minerva minerva)

# Platform-independent application sources (shared with firmware and test build)
include(../cmake/Example1Sources.cmake)

# Simulation PSAL
target_sources(${PROJECT_COMMON} PRIVATE
    ../targets/sim/psal/Keyboard.cpp
    ../targets/sim/psal/main.cpp
    ../targets/sim/psal/PsalSim.cpp
)
