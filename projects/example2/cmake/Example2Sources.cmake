# Platform-independent application sources for example2 (class library, main() is in the PSAL).
# Included by the firmware build (h533/), the simulation (sim/) and the test build (tests/).
# Requires PROJECT_COMMON to be set by the including CMakeLists.txt.

set(EXAMPLE2_SRC ${CMAKE_CURRENT_LIST_DIR}/../src)

target_sources(${PROJECT_COMMON} PRIVATE
    ${EXAMPLE2_SRC}/app/LibraryVersions.cpp
    ${EXAMPLE2_SRC}/app/app/Application.cpp
    ${EXAMPLE2_SRC}/app/app/ApplicationHighPrio.cpp
    ${EXAMPLE2_SRC}/app/app/ApplicationLowPrio.cpp
    ${EXAMPLE2_SRC}/app/kojin/GndVersion.cpp
    ${EXAMPLE2_SRC}/app/kojin/HighPrioModulesDispatch.cpp
    ${EXAMPLE2_SRC}/app/kojin/LowPrioModulesDispatch.cpp
    ${EXAMPLE2_SRC}/app/kojin/MsgDispatch.cpp
    ${EXAMPLE2_SRC}/app/modules/ConsoleModule.cpp
    ${EXAMPLE2_SRC}/app/modules/Lps22dfModule.cpp
    ${EXAMPLE2_SRC}/app/modules/Lsm6dsv16xModule.cpp
    ${EXAMPLE2_SRC}/app/modules/SensorModule.cpp
    ${EXAMPLE2_SRC}/app/modules/Sht40Module.cpp
    ${EXAMPLE2_SRC}/app/modules/Stts22hModule.cpp
)
