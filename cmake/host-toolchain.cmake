# Compiler of the PC projects (tests, simulations, pc_basic), selected by the host:
# - Linux (devcontainer, see .devcontainer/): Clang from the Ubuntu archive with lld. The expected major version is
#   checked, so that another compiler is never used unnoticed.
# - Windows: MSVC (cl) from the environment that CMake Tools or the Developer PowerShell sets up (until the
#   devcontainer is the only toolchain).

if(CMAKE_HOST_WIN32)
	set(CMAKE_C_COMPILER cl)
	set(CMAKE_CXX_COMPILER cl)
	return()
endif()

set(HOST_CLANG_VERSION 22) # clang-22 of the image (.devcontainer/Dockerfile, LLVM_VERSION)

find_program(CMAKE_C_COMPILER clang-${HOST_CLANG_VERSION} REQUIRED)
find_program(CMAKE_CXX_COMPILER clang++-${HOST_CLANG_VERSION} REQUIRED)
set(CMAKE_LINKER_TYPE LLD)

execute_process(COMMAND ${CMAKE_CXX_COMPILER} -dumpversion OUTPUT_VARIABLE HOST_CLANG_FULL_VERSION
                OUTPUT_STRIP_TRAILING_WHITESPACE)
string(REGEX MATCH "^[0-9]+" HOST_CLANG_MAJOR "${HOST_CLANG_FULL_VERSION}")
if(NOT HOST_CLANG_MAJOR STREQUAL HOST_CLANG_VERSION)
	message(FATAL_ERROR "${CMAKE_CXX_COMPILER} is version ${HOST_CLANG_FULL_VERSION}, expected ${HOST_CLANG_VERSION}.")
endif()
