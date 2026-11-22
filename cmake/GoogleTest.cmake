# GoogleTest fuer die Unit-Test-Projekte (projects/*/tests/).
# Einbinden nach gnd (add_subdirectory). GoogleTest braucht Exceptions und RTTI, das Framework verwendet beides nicht:
# Die Flags haengen deshalb am Target gtest und gelten fuer alles, was gegen GoogleTest linkt.

include_guard(GLOBAL)
include(FetchContent)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK ON CACHE BOOL "" FORCE) # GTest::gmock for PSAL mocks (docs/psal-mocking.md)

FetchContent_Declare(
	googletest
	URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
	URL_HASH SHA256=f179ec217f9b3b3f3c6e8b02d3e7eda997b49e4ce26d6b235c9053bec9c0bf9f
	DOWNLOAD_EXTRACT_TIMESTAMP ON
	SYSTEM
)
FetchContent_MakeAvailable(googletest)

if(MSVC)
	target_compile_options(gtest PUBLIC /EHsc /GR)
endif()

include(GoogleTest)
# CTest instead of only enable_testing(): writes DartConfiguration.tcl, which ctest -T test (CMake Tools) looks for.
# The dashboard targets of CTest (Experimental, Nightly, ...) are not wanted.
set_property(GLOBAL PROPERTY CTEST_TARGETS_ADDED 1)
include(CTest)

# Targets coverage and coverage_clean of the preset Coverage: gnd_add_coverage(<test executable>).
include(${CMAKE_CURRENT_LIST_DIR}/Coverage.cmake)
