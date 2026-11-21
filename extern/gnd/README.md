# gnd

Platform-independent messaging framework for bare-metal firmware. MISRA C++:2023 target.

## This directory

This is the root of the **future `gnd` git submodule**. When extracted, this directory
becomes a self-contained repository.

## Directory layout

```
gnd/
├── src/
│   └── gnd/          ← all gnd headers and sources
│       ├── Status.h
│       ├── RawMsg.h
│       ├── Dispatch.h
│       ├── GndAsserts.h
│       ├── CriticalSection.h   ← interface; implementation is a link-time hook in the PAL
│       ├── TypeId.h
│       ├── buffer/
│       ├── internal/
│       └── timer/
└── (tests/ live at the monorepo root for now; will move here on extraction)
```

## Include path convention

Add `<repo-root>/src/` to the include path. Headers are then included as:

```cpp
#include "gnd/Status.h"
#include "gnd/buffer/MessageBuffer.h"
```

## Dependencies

- `config/` headers from the application (config-contract, see `docs/config-contract.md`)
- No dependencies on other libraries

## Link-time hooks

The application provides one `.cpp` file each for:
- `gnd::CriticalSection` (constructor/destructor)
- `gnd::timer::getTick()`
- `gnd::internal::core_assert_hook()`

See `docs/config-contract.md` for details and templates.

## Monorepo note

The cmake wiring is in `CMakeLists.txt` of this directory (target-injection: `add_subdirectory()` adds the
sources to `${PROJECT_COMMON}`). The warning settings (`cmake/Warnings.cmake`) are at the repo root; on submodule
extraction they stay with the products.
