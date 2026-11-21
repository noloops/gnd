# Platform-independent application sources for example1 (class library, main() is in the PSAL).
# Included by the firmware build (h533/), the simulation (sim/) and the test build (tests/).
# Requires PROJECT_COMMON to be set by the including CMakeLists.txt.

set(EXAMPLE1_SRC ${CMAKE_CURRENT_LIST_DIR}/../src)

target_sources(${PROJECT_COMMON} PRIVATE
    ${EXAMPLE1_SRC}/app/LibraryVersions.cpp
    ${EXAMPLE1_SRC}/app/app/Application.cpp
    ${EXAMPLE1_SRC}/app/app/ApplicationHighPrio.cpp
    ${EXAMPLE1_SRC}/app/app/ApplicationLowPrio.cpp
    ${EXAMPLE1_SRC}/app/kojin/GndVersion.cpp
    ${EXAMPLE1_SRC}/app/kojin/HighPrioModulesDispatch.cpp
    ${EXAMPLE1_SRC}/app/kojin/LowPrioModulesDispatch.cpp
    ${EXAMPLE1_SRC}/app/kojin/MsgDispatch.cpp
    ${EXAMPLE1_SRC}/app/modules/ButtonModule.cpp
    ${EXAMPLE1_SRC}/app/modules/ConsoleModule.cpp
    ${EXAMPLE1_SRC}/app/modules/HighPrioTextModule.cpp
    ${EXAMPLE1_SRC}/app/modules/LedModule.cpp
)
