# Toolchain fuer Cortex-M33 (z.B. STM32H533, Nucleo-H533RE) mit arm-none-eabi-gcc.
# Der Compiler wird im PATH gesucht und, falls gesetzt, in der STM32CubeCLT (Umgebungsvariable STM32CLT_PATH).

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(ARM_TOOLCHAIN_HINTS "")
if(DEFINED ENV{STM32CLT_PATH})
	list(APPEND ARM_TOOLCHAIN_HINTS "$ENV{STM32CLT_PATH}/GNU-tools-for-STM32/bin")
endif()

find_program(CMAKE_C_COMPILER arm-none-eabi-gcc HINTS ${ARM_TOOLCHAIN_HINTS} REQUIRED)
find_program(CMAKE_CXX_COMPILER arm-none-eabi-g++ HINTS ${ARM_TOOLCHAIN_HINTS} REQUIRED)
find_program(CMAKE_OBJCOPY arm-none-eabi-objcopy HINTS ${ARM_TOOLCHAIN_HINTS} REQUIRED)
find_program(CMAKE_SIZE arm-none-eabi-size HINTS ${ARM_TOOLCHAIN_HINTS} REQUIRED)
set(CMAKE_ASM_COMPILER ${CMAKE_C_COMPILER})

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
