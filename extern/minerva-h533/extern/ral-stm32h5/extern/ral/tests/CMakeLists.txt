# Tests of ral, on the PC only: unit tests (Catch2), the assert at run time, and files that must not compile.
# Part of ral (later its own repository, with tests/ next to src/): they use only the headers of ral and the made-up registers of
# TestRegisters.h, not the generated code of a library.

include(FetchContent)
FetchContent_Declare(
	Catch2
	URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.zip
	URL_HASH SHA256=7509086e230246c393e82a4065b0c2b3b934c3f9e0572b7ab4927a74cf50efc0
	DOWNLOAD_EXTRACT_TIMESTAMP ON
	SYSTEM
)
FetchContent_MakeAvailable(Catch2)
include(Catch)

# The warnings of the project that includes ral, or the same ones when ral is built on its own.
add_library(ral_test_options INTERFACE)
if(TARGET project_options)
	target_link_libraries(ral_test_options INTERFACE project_options)
else()
	target_compile_options(ral_test_options INTERFACE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow)
endif()

add_executable(ral_test
	unit/FieldTest.cpp
	unit/RegTest.cpp
	unit/BitsTest.cpp
	unit/FieldArrayTest.cpp
	unit/UnexpectedAssert.cpp
)
target_include_directories(ral_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ral_test PRIVATE ral ral_test_options Catch2::Catch2WithMain)
catch_discover_tests(ral_test)

add_executable(ral_assert_test assert/AssertTest.cpp)
target_include_directories(ral_assert_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ral_assert_test PRIVATE ral ral_test_options)
add_test(NAME ral.assert.ValueOutOfRange COMMAND ral_assert_test value)
set_tests_properties(ral.assert.ValueOutOfRange PROPERTIES PASS_REGULAR_EXPRESSION "ral_assert_failed\\(1\\)")
add_test(NAME ral.assert.IndexOutOfRange COMMAND ral_assert_test index)
set_tests_properties(ral.assert.IndexOutOfRange PROPERTIES PASS_REGULAR_EXPRESSION "ral_assert_failed\\(2\\)")

# Each file must NOT compile. A test builds its target and passes if the compiler output contains the expected
# message, so a file that fails for another reason (e.g. a typo) does not pass by accident.
function(ral_compile_fail name regex)
	add_library(compile_fail_${name} OBJECT EXCLUDE_FROM_ALL compile_fail/${name}.cpp)
	target_include_directories(compile_fail_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(compile_fail_${name} PRIVATE ral)
	add_test(NAME ral.compile_fail.${name}
		COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target compile_fail_${name})
	set_tests_properties(ral.compile_fail.${name} PROPERTIES PASS_REGULAR_EXPRESSION "${regex}")
endfunction()

ral_compile_fail(BitAbove31 "bit position above 31")
ral_compile_fail(InvalidField "hi must be above lo")
ral_compile_fail(ValueOutOfRangeConstant "the value does not fit into the field")
ral_compile_fail(ValueOutOfRange "non-constexpr function 'ral_assert_failed'")
ral_compile_fail(FieldOfOtherRegister "no matching (member )?function for call to 'create'")
ral_compile_fail(BitsOfOtherRegister "invalid operands to binary expression")
ral_compile_fail(RegOfOtherRegister "no viable overloaded '='")
ral_compile_fail(SignedValue "is_unsigned_v<int>")
ral_compile_fail(WideValue "sizeof.unsigned long long. <= sizeof.unsigned int.")
ral_compile_fail(BoolOnField "set<T>.bool. is for single bits")
ral_compile_fail(RawValue "private constructor")
ral_compile_fail(PlainEnum "E must be an enum class")
ral_compile_fail(FieldArrayOfOtherRegister "no matching (member )?function for call to 'at'")
ral_compile_fail(FieldArrayNotDivisible "the width does not divide the bits hi:lo")
ral_compile_fail(FieldArrayAbove31 "bit position above 31")
ral_compile_fail(ArrayWithoutIndex "a field array needs at<T>.index.")
ral_compile_fail(AtOfAField "not a field array")
ral_compile_fail(IndexOutOfRange "non-constexpr function 'ral_assert_failed'")
