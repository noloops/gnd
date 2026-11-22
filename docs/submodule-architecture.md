# Library Architecture: Git Submodules and Target-Injection

## Overview

The libraries gnd, minerva and minerva-h533 are distributed as three independent git submodules. Each submodule
follows a shared directory convention. The product repository owns all configuration, test
execution, and the CMake wiring that connects the submodules.

**Guiding principles:**

- Convention over configuration: include paths and source injection follow a fixed structure;
  no per-library CMake configuration is needed in the product.
- Target-injection: submodule cmake files append sources and include paths to CMake targets
  defined by the product. The product controls what gets compiled with what access.
- Tests run in the product repository: submodules ship test files but no test configuration.
  The product provides the config and runs all tests. This means tests run against the actual
  product configuration — closer to the real deployment.

---

## Submodule Directory Convention

Every library submodule follows this layout (`<module>` is the include root and the namespace, e.g. `gnd`;
minerva-h533 uses `minerva/drv`):

```
git-submodule/
├── src/                        # Platform-independent code
│   └── <module>/
│       ├── ClassName.h
│       └── ClassName.cpp
├── targets/                    # Platform-specific code
│   └── h533/
│       └── <module>/
│           ├── ClassName.h
│           └── ClassName.cpp
└── tests/                      # Test files (no config, no CMakeLists.txt entry point)
    └── mocks/
```

**Include path convention:**

| Path | Provides |
|---|---|
| `<submodule>/src/` | `#include "gnd/ClassName.h"`, `#include "minerva/ClassName.h"` |
| `<submodule>/targets/h533/` | `#include "minerva/drv/ExtiInput.h"` |

Both roots are set up by the product CMakeLists.txt. The submodules themselves do not set
include paths.

**Naming:** the namespace follows the name of the submodule, one level per dash: `gnd` -> `gnd`,
`minerva` -> `minerva`. A platform library of a product family carries the family name and the platform
(`minerva-h533`), so that the family library stays platform-independent and every platform has its own version.
All platform libraries of the family use the same namespace `minerva::drv` (`#include "minerva/drv/..."`): two of
them in one build collide with a compile or link error instead of being mixed unnoticed.

---

## The Three Submodules

### `gnd`

The platform-independent messaging framework. No dependencies on other libraries.

```
gnd/
├── src/
│   └── gnd/
│       ├── Status.h
│       ├── RawMsg.h
│       ├── Dispatch.h
│       ├── GndAsserts.h
│       ├── CriticalSection.h      # interface; implementation is a link-time hook in the PSAL
│       ├── TypeId.h
│       ├── buffer/
│       │   ├── IdleGuard.h
│       │   ├── IdleGuard.cpp
│       │   ├── IdleManager.h
│       │   ├── IdleManager.cpp
│       │   ├── MessageBuffer.h
│       │   ├── MessageBuffer.cpp
│       │   ├── SignalBuffer.h
│       │   └── SignalBuffer.cpp
│       ├── internal/
│       │   ├── AssertHandler.h
│       │   └── CopyBytes.h
│       └── timer/
│           ├── Tick.h
│           ├── Timer.h
│           ├── TimeoutManager.h
│           ├── TimeoutManager.cpp
│           └── TimeoutElement.h
└── tests/
    └── mocks/
        ├── CriticalSectionMock.cpp  # test implementation of the CriticalSection hook
        ├── TickMock.cpp
        └── TestAssertHook.cpp
```

Link-time hooks (`CriticalSection`, `getTick`, `core_assert_hook`) are provided by the
application's PSAL, not by `gnd`. The mocks in `tests/mocks/` are the test equivalents.

### `minerva`

Thin interface layer between drivers and the application message bus. Header-only; no
platform-specific code, no tests.

```
minerva/
└── src/
    └── minerva/
        ├── Dispatcher.h      # sendMsg<T>() → sendRawMsg() (defined by application)
        └── DriverMsgs.h      # POD messages sent by driver callbacks
```

`DriverMsgs.h` includes `config/TypeIds.h` from the application (config-contract). The
application registers the TypeIds of the driver messages there.

### `minerva-h533`

STM32H533 peripheral drivers, the H533 platform of the minerva family. All code is
platform-specific; no platform-independent sources,
no tests (compile-check only).

```
minerva-h533/
├── targets/
│   └── h533/
│       └── minerva/drv/
│           ├── ExtiInput.h
│           ├── ExtiInput.cpp
│           ├── OutputPin.h
│           ├── OutputPin.cpp
│           ├── TickTimer.h
│           ├── TickTimer.cpp
│           ├── Uart.h
│           └── Uart.cpp
└── third_party/
    └── st/                   # CMSIS headers and startup (Apache-2.0), not a submodule
        └── CMSIS/
```

### `kojin` (tool)

Code generator (Python 3) for applications on gnd: ModuleIds, TypeIds and the wiring of the modules
(`src/app/kojin/`, namespace `kojin`). Not a library: the product calls it from a VS Code task (`kojin: <project>`) and
commits the generated files; CMake does not use the submodule. gnd does not know it. See
`extern/kojin/README.md`.

```
kojin/
├── kojin.py
├── templates/            # copied unchanged into src/app/kojin/
└── README.md
```

---

## Target-Injection

### Concept

The product defines two CMake targets:

| Target variable | Type | Purpose |
|---|---|---|
| `${PROJECT_COMMON}` | `OBJECT` library | Platform-independent sources; only `src/` include roots |
| `${PROJECT_PLATFORM}` | Executable or library | Platform-specific sources; adds `targets/h533/` include root |

`PROJECT_PLATFORM` links `PROJECT_COMMON`. The product sets these variables before including
any submodule cmake files.

Submodule cmake files are simple: they append sources and include paths to whichever target
is appropriate. They never create targets themselves.

### Access Control

Because `PROJECT_COMMON` is an OBJECT library compiled with only `src/` include paths,
platform-independent code **cannot** include `minerva/drv/ExtiInput.h` — the compiler will
reject it with a missing-header error. This is enforced at compile time, not by convention.

PSAL code, which is added to `PROJECT_PLATFORM`, has access to both include roots.

### Product CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.28)
project(my_product LANGUAGES C CXX ASM)

# Define the two injection targets.
# PROJECT_COMMON: platform-independent code, restricted include paths.
# PROJECT_PLATFORM: platform-specific code and the final binary.
add_library(common OBJECT)
add_executable(my_product)
target_link_libraries(my_product PRIVATE common)

set(PROJECT_COMMON common)
set(PROJECT_PLATFORM my_product)

# Config-contract: both targets see the application config.
target_include_directories(${PROJECT_COMMON}   PRIVATE ${CMAKE_SOURCE_DIR}/config)
target_include_directories(${PROJECT_PLATFORM} PRIVATE ${CMAKE_SOURCE_DIR}/config)

# gnd: platform-independent
target_include_directories(${PROJECT_COMMON} PRIVATE extern/gnd/src)
include(extern/gnd/cmake/sources.cmake)

# minerva: header-only, include path only
target_include_directories(${PROJECT_COMMON} PRIVATE extern/minerva/src)

# minerva-h533: platform-specific
target_include_directories(${PROJECT_PLATFORM} PRIVATE extern/minerva-h533/targets/h533)
target_include_directories(${PROJECT_PLATFORM} SYSTEM PRIVATE
    extern/minerva-h533/third_party/st/CMSIS/Include
    extern/minerva-h533/third_party/st/CMSIS/Device/ST/STM32H5xx/Include)
include(extern/minerva-h533/cmake/sources.cmake)

# Application sources
target_sources(${PROJECT_COMMON} PRIVATE
    src/app/modules/ButtonModule.cpp
    src/app/modules/LedModule.cpp
    src/app/kojin/MsgDispatch.cpp
)
target_sources(${PROJECT_PLATFORM} PRIVATE
    targets/h533/psal/Board.cpp
    targets/h533/psal/PsalH533.cpp
    targets/h533/psal/Interrupts.cpp
    targets/h533/psal/main.cpp
    targets/h533/psal/init_stubs.c
)
```

### Submodule cmake Files

Each submodule provides a single `cmake/sources.cmake` that uses only `target_sources` and
`target_include_directories`. No targets are created; no `find_package`; no conditionals.

```cmake
# extern/gnd/cmake/sources.cmake
target_sources(${PROJECT_COMMON} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../src/gnd/buffer/MessageBuffer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../src/gnd/buffer/SignalBuffer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../src/gnd/timer/TimeoutManager.cpp
)
```

```cmake
# extern/minerva-h533/cmake/sources.cmake
target_sources(${PROJECT_PLATFORM} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../targets/h533/minerva/drv/ExtiInput.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../targets/h533/minerva/drv/OutputPin.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../targets/h533/minerva/drv/TickTimer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../targets/h533/minerva/drv/Uart.cpp
)
```

`minerva` has no `sources.cmake` — it is header-only.

---

## Test Strategy

Tests are shipped inside the submodules (`tests/`) but executed from the product repository.
The product provides the CMake entry point, the config headers, and the test target definition.

**Why no self-contained tests:**
Submodule tests require `config/ErrorId.h`, `config/ModuleId.h`, etc. (the config-contract).
Rather than maintaining a separate minimal test config in each submodule, the product config
is used directly. This means gnd's buffer tests run with the real `ModuleId` values — the
same ones used in production.

**Implication:** the product config must satisfy the config-contract of every submodule used.
This is already guaranteed for production code; tests simply enforce the same contract.

**Test target in the product:**

```cmake
add_executable(gnd_tests)
target_sources(gnd_tests PRIVATE
    extern/gnd/tests/mocks/CriticalSectionMock.cpp
    extern/gnd/tests/mocks/TickMock.cpp
    extern/gnd/tests/mocks/TestAssertHook.cpp
    extern/gnd/tests/AssertTest.cpp
    extern/gnd/tests/StatusTest.cpp
    extern/gnd/tests/MessageBufferTest.cpp
    # ...
)
target_include_directories(gnd_tests PRIVATE
    extern/gnd/src   # gnd/ headers
    extern/minerva/src
    ${CMAKE_SOURCE_DIR}/config
)
target_link_libraries(gnd_tests PRIVATE GTest::gtest_main)
```

---

## Product Repository Layout

```
product/
├── extern/
│   ├── gnd/        ← git submodule
│   ├── minerva/        ← git submodule
│   ├── minerva-h533/   ← git submodule
│   └── kojin/          ← git submodule (code generator)
├── config/               ← application config (config-contract)
├── src/
│   ├── app/
│   └── psal/
│       ├── h533/         ← PSAL implementation + link-time hooks
│       └── pc/           ← PC simulation
├── docs/
└── CMakeLists.txt
```

`.gitmodules`:
```ini
[submodule "extern/gnd"]
    path = extern/gnd
    url = https://github.com/noloops/gnd.git

[submodule "extern/minerva"]
    path = extern/minerva
    url = https://github.com/noloops/minerva.git

[submodule "extern/minerva-h533"]
    path = extern/minerva-h533
    url = https://github.com/noloops/minerva-h533.git

[submodule "extern/kojin"]
    path = extern/kojin
    url = https://github.com/noloops/kojin.git
```

---

## Library Versions

Each submodule has a single version number, `kVersion` (`std::uint32_t`), in its own `Version.h`. The numbers
are independent of each other (currently gnd 2, minerva 5, minerva-h533 8).

- **Equality, no ranges:** the submodules are small and internal; a user requires exactly one version.
- **Each library checks the one directly below it**, with a `static_assert` in its `Version.h`, which includes
  the `Version.h` below it: `minerva/Version.h` checks gnd, `minerva/drv/Version.h` checks minerva.
  `gnd/Version.h` checks nothing.
- **No double checks:** whoever checks a library does not check the libraries below it.
- **Every build checks the topmost library it uses.** The libraries do not include their `Version.h`
  themselves; only the application does, from dedicated `.cpp` files. Every version error therefore points to
  one of these files:

| File | Build | Checks |
|---|---|---|
| `src/app/LibraryVersions.cpp` | all (firmware, simulation, tests) | minerva (and through it gnd) |
| `targets/h533/psal/DriverVersion.cpp` | firmware only | minerva-h533 (and through it minerva and gnd) |
| `projects/pc_basic/LibraryVersions.cpp` | pc_basic | gnd |
| `src/app/kojin/GndVersion.cpp` | all with kojin | gnd, for the generated code (copied by kojin) |

  In the firmware, minerva is thereby checked twice (by the application and by minerva-h533). This costs nothing
  extra: after a minerva update, both expected numbers have to be adjusted anyway. In return, the simulation and
  the tests, which do not use minerva-h533, check their libraries as well. The generated code uses gnd directly,
  so kojin checks gnd itself with `GndVersion.cpp`, like a library above gnd: the version it requires
  is part of its template.

- When a version is increased is not decided yet.

---

## Notes

- The link-time hooks (`CriticalSection`, `getTick`, `core_assert_hook`) are defined in the
  PSAL and added to `PROJECT_PLATFORM`. On PC (simulation), a separate `targets/sim/psal/` provides
  them instead.
- MISRA analysis (Axivion) runs on the product repository. Third-party code in
  `minerva-h533/third_party/st/` is excluded from analysis there, as today.
- The `PROJECT_COMMON` / `PROJECT_PLATFORM` variable names are a product-level convention.
  The names themselves are not fixed; what matters is that they are set before any submodule
  cmake file is included.
