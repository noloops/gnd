# minerva - header-only, target-injection.
# Requires PROJECT_COMMON to be defined by the including project before add_subdirectory().

target_include_directories(${PROJECT_COMMON} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
