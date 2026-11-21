# pc_basic: minimal gnd example on the PC.

cmake_minimum_required(VERSION 3.28)
project(pc_basic LANGUAGES CXX)

include(../../cmake/Warnings.cmake)

# Single target - no platform split: pc_basic has no hardware drivers.
add_executable(pc_basic)
set(PROJECT_COMMON pc_basic)
target_compile_features(${PROJECT_COMMON} PUBLIC cxx_std_17)
set_target_properties(${PROJECT_COMMON} PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(${PROJECT_COMMON} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}        # config-root: #include "config/ScopeId.h" resolves here
)
gnd_set_warnings(${PROJECT_COMMON})

add_subdirectory(../../extern/gnd gnd)
add_subdirectory(../../extern/minerva minerva)

target_sources(${PROJECT_COMMON} PRIVATE
    AssertHook.cpp
    CriticalSection.cpp
    LibraryVersions.cpp
    SimulatedTick.cpp
    main.cpp
)
