# Strict warnings for all project targets (framework, tests, projects): MSVC on Windows, GCC for the firmware and
# Clang on Linux (devcontainer) share the second set. Flags apply to C++ sources only; vendor C and assembly files
# are unaffected.
function(gnd_set_warnings target)
	if(MSVC)
		set(flags
			/W4 /WX /permissive- /Zc:__cplusplus /utf-8
			/external:anglebrackets /external:W0
			# C4063: "case is not a valid value for the enum type" - fires for every switch on
			# opaque enums (gnd::TypeId). GCC and Clang do not warn here.
			/wd4063)
	else()
		set(flags
			-Wall -Wextra -Wpedantic -Werror
			-Wconversion -Wsign-conversion -Wshadow
			-Wold-style-cast -Wcast-align -Wnon-virtual-dtor
			-Woverloaded-virtual -Wnull-dereference -Wdouble-promotion)
	endif()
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
