# Unit tests for minerva (PC, GoogleTest).
# Tests and test sources live in the minerva submodule (extern/minerva/tests), like the gnd tests.
# Dispatcher.h and DriverMsgs.h are interfaces with link-time hooks (config contract) and are tested in the
# applications; the platform-independent helpers are tested here.

cmake_minimum_required(VERSION 3.28)
project(minerva_tests LANGUAGES CXX)

include(../../cmake/Warnings.cmake)
include(../../cmake/GoogleTest.cmake)

add_executable(minerva_tests)
set(PROJECT_COMMON minerva_tests)
target_compile_features(${PROJECT_COMMON} PUBLIC cxx_std_17)
set_target_properties(${PROJECT_COMMON} PROPERTIES CXX_EXTENSIONS OFF)
gnd_set_warnings(${PROJECT_COMMON})

add_subdirectory(../../extern/minerva minerva)

set(MINERVA_TESTS ${CMAKE_CURRENT_SOURCE_DIR}/../../extern/minerva/tests)
target_sources(${PROJECT_COMMON} PRIVATE
    ${MINERVA_TESTS}/UniqueEnumQueueTest.cpp
)

target_link_libraries(${PROJECT_COMMON} PRIVATE GTest::gtest_main)
gtest_discover_tests(${PROJECT_COMMON} DISCOVERY_MODE PRE_TEST)
gnd_add_coverage(${PROJECT_COMMON})
