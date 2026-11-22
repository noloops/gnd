# Unit tests for gnd (PC, GoogleTest).
# Builds the library with its own test configuration (config/), independent of any application.

cmake_minimum_required(VERSION 3.28)
project(gnd_tests LANGUAGES CXX)

include(../../cmake/Warnings.cmake)
include(../../cmake/GoogleTest.cmake)

add_executable(gnd_tests)
set(PROJECT_COMMON gnd_tests)
target_compile_features(${PROJECT_COMMON} PUBLIC cxx_std_17)
set_target_properties(${PROJECT_COMMON} PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(${PROJECT_COMMON} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}           # config-root: #include "config/ScopeId.h" resolves here
)
gnd_set_warnings(${PROJECT_COMMON})

add_subdirectory(../../extern/gnd gnd)

# Tests and test support live in the gnd submodule.
set(GND_TESTS ${CMAKE_CURRENT_SOURCE_DIR}/../../extern/gnd/tests)
target_include_directories(${PROJECT_COMMON} PRIVATE ${GND_TESTS})

# Link-time hooks of gnd (getTick, CriticalSection, core_assert_hook)
target_sources(${PROJECT_COMMON} PRIVATE
    ${GND_TESTS}/support/CriticalSectionMock.cpp
    ${GND_TESTS}/support/TestAssertHook.cpp
    ${GND_TESTS}/support/TickMock.cpp
)

# Mocks for PSAL methods replaced at link time (docs/psal-mocking.md)
target_sources(${PROJECT_COMMON} PRIVATE
    ${GND_TESTS}/support/MockRegistry.cpp
)

target_sources(${PROJECT_COMMON} PRIVATE
    ${GND_TESTS}/AssertTest.cpp
    ${GND_TESTS}/DispatchTest.cpp
    ${GND_TESTS}/IdleManagerTest.cpp
    ${GND_TESTS}/MessageBufferTest.cpp
    ${GND_TESTS}/MockRegistryTest.cpp
    ${GND_TESTS}/MsgSpyTest.cpp
    ${GND_TESTS}/RawMsgTest.cpp
    ${GND_TESTS}/SignalBufferTest.cpp
    ${GND_TESTS}/StatusTest.cpp
    ${GND_TESTS}/TimeoutManagerTest.cpp
    ${GND_TESTS}/TypeIdTest.cpp
)

target_link_libraries(${PROJECT_COMMON} PRIVATE GTest::gmock GTest::gtest_main)
gtest_discover_tests(${PROJECT_COMMON} DISCOVERY_MODE PRE_TEST)
gnd_add_coverage(${PROJECT_COMMON})
