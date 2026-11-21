# minerva::drv - target-injection.
# Requires PROJECT_PLATFORM to be defined by the including project before add_subdirectory().

target_sources(${PROJECT_PLATFORM} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/h533/minerva/drv/ExtiInput.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/h533/minerva/drv/I2cMaster.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/h533/minerva/drv/OutputPin.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/h533/minerva/drv/RalAssert.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/h533/minerva/drv/TickTimer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/h533/minerva/drv/Uart.cpp
    # ST startup code (vector table, Reset_Handler, SystemInit); the project enables the ASM language.
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/st/CMSIS/Device/ST/STM32H5xx/Source/Templates/gcc/startup_stm32h533xx.s
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/st/CMSIS/Device/ST/STM32H5xx/Source/Templates/system_stm32h5xx.c
)
target_include_directories(${PROJECT_PLATFORM} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/targets/h533
)
target_include_directories(${PROJECT_PLATFORM} SYSTEM PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/st/CMSIS/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/st/CMSIS/Device/ST/STM32H5xx/Include
)
target_compile_definitions(${PROJECT_PLATFORM} PRIVATE STM32H533xx)

# Register access layer of the STM32H5 (generated from the SVD file, later a submodule): headers only. The hook
# ral::ral_assert_failed() is in RalAssert.cpp; the project needs config::ScopeId::RalScope.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/extern/ral-stm32h5 ral-stm32h5)
target_link_libraries(${PROJECT_PLATFORM} PRIVATE ral_stm32h5)
