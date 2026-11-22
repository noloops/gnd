# Unit tests for example2 modules and PSAL helpers (PC, GoogleTest).
# The gnd library tests have their own project with their own configuration (projects/gnd_tests).

cmake_minimum_required(VERSION 3.28)
project(example2_tests LANGUAGES CXX)

include(../../../cmake/Warnings.cmake)
include(../../../cmake/GoogleTest.cmake)

# Single target - no platform split for PC tests.
add_executable(example2_tests)
set(PROJECT_COMMON example2_tests)
target_compile_features(${PROJECT_COMMON} PUBLIC cxx_std_17)
set_target_properties(${PROJECT_COMMON} PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(${PROJECT_COMMON} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..        # config-root: #include "config/ScopeId.h" resolves here
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}
)
gnd_set_warnings(${PROJECT_COMMON})

# Submodules (gnd + minerva only; no hardware drivers on PC)
add_subdirectory(../../../extern/gnd gnd)
add_subdirectory(../../../extern/minerva minerva)

# gnd test support (MsgSpy, AssertPattern) and link-time hooks: CriticalSection and core_assert_hook
# from the gnd submodule, getTick() from GndMocks.cpp (bridged through testpsal::state()).
set(GND_TESTS ${CMAKE_CURRENT_SOURCE_DIR}/../../../extern/gnd/tests)
target_include_directories(${PROJECT_COMMON} PRIVATE ${GND_TESTS})
target_sources(${PROJECT_COMMON} PRIVATE
    ${GND_TESTS}/support/CriticalSectionMock.cpp
    ${GND_TESTS}/support/TestAssertHook.cpp
    support/GndMocks.cpp
)

# example2 platform-independent application sources
include(../cmake/Example2Sources.cmake)

# example2 test sources (module tests + test PSAL)
target_sources(${PROJECT_COMMON} PRIVATE
    support/TestPsal.cpp
    CompositionTest.cpp
    ConsoleModuleTest.cpp
    Lps22dfModuleTest.cpp
    Lsm6dsv16xModuleTest.cpp
    SensorModuleTest.cpp
    SharedBusTest.cpp
    Sht40ModuleTest.cpp
    Stts22hModuleTest.cpp
)

target_link_libraries(${PROJECT_COMMON} PRIVATE GTest::gtest_main)
gtest_discover_tests(${PROJECT_COMMON} DISCOVERY_MODE PRE_TEST)
gnd_add_coverage(${PROJECT_COMMON})
