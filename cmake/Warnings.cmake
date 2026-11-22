# Strict warnings for all project targets (framework, tests, projects): the same for GCC (firmware) and Clang (PC).
# Flags apply to C++ sources only; vendor C and assembly files are unaffected.
function(gnd_set_warnings target)
	set(flags
		-Wall -Wextra -Wpedantic -Werror
		-Wconversion -Wsign-conversion -Wshadow
		-Wold-style-cast -Wcast-align -Wnon-virtual-dtor
		-Woverloaded-virtual -Wnull-dereference -Wdouble-promotion)
	target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${flags}>")
endfunction()

# Builds a firmware target (GCC) without exceptions and RTTI.
# PC builds (simulations, tests) keep exceptions: PC libraries such as a GUI connection may need them.
function(gnd_disable_exceptions target)
	if(NOT CMAKE_CROSSCOMPILING)
		message(FATAL_ERROR "gnd_disable_exceptions(${target}): only for firmware targets (GCC); PC builds keep exceptions.")
	endif()
	target_compile_options(${target} PRIVATE
	    "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti;-fno-use-cxa-atexit>")
endfunction()
