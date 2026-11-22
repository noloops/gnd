# Coverage of a test executable with the preset Coverage (Clang source-based coverage, cmake/presets/host.json).
#
# The instrumented programs write their raw profiles to <build>/profraw/ (one file per process, also for death tests;
# the path is compiled in, so it does not matter who starts the tests). Two targets evaluate them:
#   coverage_clean  removes the raw profiles and the report: before a run
#   coverage        merges the raw profiles and writes <build>/coverage/: lcov.info (shown in the editor by VS Code,
#                   Testing > "Run Tests with Coverage"), html/index.html and a summary on the console
# VS Code calls both targets itself (gnd.code-workspace, cmake.preRunCoverageTarget / postRunCoverageTarget).
# Without the preset Coverage both targets only print a note.

include_guard(GLOBAL)

# Not part of the report: GoogleTest, the tests themselves and generated files of the build.
set(GND_COVERAGE_IGNORE "_deps/|tests/|/build/")

function(gnd_add_coverage target)
	if(NOT GND_COVERAGE)
		set(note "coverage: configure with the preset Coverage")
		add_custom_target(coverage_clean COMMAND ${CMAKE_COMMAND} -E echo "${note}" VERBATIM)
		add_custom_target(coverage COMMAND ${CMAKE_COMMAND} -E echo "${note}" VERBATIM)
		return()
	endif()

	find_program(LLVM_PROFDATA llvm-profdata REQUIRED)
	find_program(LLVM_COV llvm-cov REQUIRED)
	set(raw ${CMAKE_BINARY_DIR}/profraw)
	set(out ${CMAKE_BINARY_DIR}/coverage)
	set(profile -instr-profile=${out}/coverage.profdata)
	set(ignore -ignore-filename-regex=${GND_COVERAGE_IGNORE})

	add_custom_target(coverage_clean
		COMMAND ${CMAKE_COMMAND} -E rm -rf ${raw} ${out}
		COMMENT "coverage: removing the raw profiles and the report"
		VERBATIM)
	add_custom_target(coverage
		COMMAND ${CMAKE_COMMAND} -E make_directory ${out}
		# sh for the wildcard: the number of raw profiles is only known after the run.
		COMMAND sh -c "${LLVM_PROFDATA} merge -sparse -o ${out}/coverage.profdata ${raw}/*.profraw"
		COMMAND sh -c "${LLVM_COV} export -format=lcov ${profile} '${ignore}' $<TARGET_FILE:${target}> > ${out}/lcov.info"
		COMMAND ${LLVM_COV} show -format=html -output-dir=${out}/html ${profile} ${ignore} $<TARGET_FILE:${target}>
		COMMAND ${LLVM_COV} report ${profile} ${ignore} $<TARGET_FILE:${target}>
		COMMENT "coverage: ${out}/lcov.info and ${out}/html/index.html"
		VERBATIM)
endfunction()
