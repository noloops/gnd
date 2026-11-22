# Toolchain fuer Cortex-M33 (z.B. STM32H533, Nucleo-H533RE) mit arm-none-eabi-gcc.
# Einzige Quelle ist die STM32CubeCLT (Umgebungsvariable STM32CLT_PATH): kein Fallback auf den PATH, damit nie
# unbemerkt ein anderer Compiler verwendet wird. Die erwartete Version wird geprueft.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(ARM_TOOLCHAIN_VERSION 14.3.1) # GNU Tools for STM32 aus der STM32CubeCLT 1.23.0

if(NOT DEFINED ENV{STM32CLT_PATH})
	message(FATAL_ERROR "STM32CLT_PATH ist nicht gesetzt: STM32CubeCLT installieren (setzt die Variable) und VS Code bzw. die Shell neu starten.")
endif()
file(TO_CMAKE_PATH "$ENV{STM32CLT_PATH}" STM32CLT_PATH)
set(ARM_TOOLCHAIN_BIN "${STM32CLT_PATH}/GNU-tools-for-STM32/bin")

find_program(CMAKE_C_COMPILER arm-none-eabi-gcc PATHS ${ARM_TOOLCHAIN_BIN} NO_DEFAULT_PATH REQUIRED)
find_program(CMAKE_CXX_COMPILER arm-none-eabi-g++ PATHS ${ARM_TOOLCHAIN_BIN} NO_DEFAULT_PATH REQUIRED)
find_program(CMAKE_OBJCOPY arm-none-eabi-objcopy PATHS ${ARM_TOOLCHAIN_BIN} NO_DEFAULT_PATH REQUIRED)
find_program(CMAKE_SIZE arm-none-eabi-size PATHS ${ARM_TOOLCHAIN_BIN} NO_DEFAULT_PATH REQUIRED)
set(CMAKE_ASM_COMPILER ${CMAKE_C_COMPILER})

execute_process(COMMAND ${CMAKE_C_COMPILER} -dumpfullversion OUTPUT_VARIABLE ARM_GCC_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT ARM_GCC_VERSION VERSION_EQUAL ARM_TOOLCHAIN_VERSION)
	message(FATAL_ERROR "arm-none-eabi-gcc ${ARM_GCC_VERSION} in ${ARM_TOOLCHAIN_BIN}, erwartet ${ARM_TOOLCHAIN_VERSION}: STM32CLT_PATH zeigt auf die falsche STM32CubeCLT.")
endif()

set(ARM_CPU_FLAGS "-mcpu=cortex-m33 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard")

set(CMAKE_C_FLAGS_INIT "${ARM_CPU_FLAGS} -fdata-sections -ffunction-sections")
set(CMAKE_CXX_FLAGS_INIT "${ARM_CPU_FLAGS} -fdata-sections -ffunction-sections -fno-exceptions -fno-rtti -fno-threadsafe-statics")
set(CMAKE_ASM_FLAGS_INIT "${ARM_CPU_FLAGS} -x assembler-with-cpp")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${ARM_CPU_FLAGS} --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,--print-memory-usage")

set(CMAKE_C_FLAGS_DEBUG_INIT "-O0 -g3")
set(CMAKE_CXX_FLAGS_DEBUG_INIT "-O0 -g3")
set(CMAKE_C_FLAGS_RELEASE_INIT "-Os -g0")
set(CMAKE_CXX_FLAGS_RELEASE_INIT "-Os -g0")

set(CMAKE_EXECUTABLE_SUFFIX_C ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_ASM ".elf")
