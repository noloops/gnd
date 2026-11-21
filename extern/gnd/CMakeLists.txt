# gnd - target-injection.
# Requires PROJECT_COMMON to be defined by the including project before add_subdirectory().

target_sources(${PROJECT_COMMON} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gnd/buffer/IdleGuard.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gnd/buffer/MessageBuffer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gnd/buffer/SignalBuffer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gnd/timer/TimeoutManager.cpp
)
target_include_directories(${PROJECT_COMMON} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
