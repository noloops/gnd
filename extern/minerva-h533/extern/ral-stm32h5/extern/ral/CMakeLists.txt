# ral: infrastructure of the register access layers, independent of the family. Header only.
# Whoever links must define the hook ral::ral_assert_failed() (src/ral/Errors.h).
add_library(ral INTERFACE)
target_include_directories(ral INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(ral INTERFACE cxx_std_17)

# Tests on the PC (unit tests with Catch2, the assert at run time, compile-fail tests).
option(RAL_TESTS "Build the tests of ral" OFF)
if(RAL_TESTS)
	add_subdirectory(tests)
endif()
