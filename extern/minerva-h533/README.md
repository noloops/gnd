# minerva-h533

STM32H533 peripheral drivers for use with gnd and minerva.

The name says where the library belongs: it is the STM32H533 platform of the minerva product family.
Another microcontroller of the family gets its own library, e.g. `minerva-g0`,
so that minerva stays platform-independent and every platform has its own version. The namespace is the same for
every platform library: `minerva::drv`, included as `minerva/drv/...`. The code that uses the drivers (the PSAL) is
platform-specific anyway. Two platform libraries in one build collide (same names in the same namespace) and fail
with a compile or link error instead of being mixed unnoticed.

## This directory

This is the root of the **future `minerva-h533` git submodule**.

## Directory layout

```
minerva-h533/
├── targets/
│   └── h533/
│       └── minerva/drv/    ← driver headers and sources (ExtiInput, I2cMaster, OutputPin, TickTimer, Uart)
├── extern/
│   └── ral-stm32h5/        ← register access layer, generated from the SVD file (later a submodule)
└── third_party/
    └── st/                 ← CMSIS vendor code (Apache-2.0), not a submodule
        └── CMSIS/          ← headers, startup_stm32h533xx.s, system_stm32h5xx.c (Device/ST/STM32H5xx/Source/Templates)
```

## Include path convention

Two include roots, both added by the cmake helper:

| Root | Provides |
|---|---|
| `targets/h533/` | `#include "minerva/drv/ExtiInput.h"` etc. |
| `extern/ral-stm32h5/src`, `.../extern/ral/src` | `#include "periph/gpio/Gpio.h"`, `#include "ral/Bits.h"` (via the target `ral_stm32h5`) |
| `third_party/st/...` | ST CMSIS headers: startup, `SystemInit`, `IRQn_Type`, NVIC (as SYSTEM includes) |

## Dependencies

- gnd (`gnd/RawMsg.h`)
- minerva (`minerva/Dispatcher.h`, `minerva/DriverMsgs.h`)
- `config/ModuleId.h`, `config/TypeIds.h` from the application (config-contract)
- ral-stm32h5 (bundled in `extern/ral-stm32h5/`): all peripheral registers
- ST CMSIS (bundled in `third_party/st/`); the ST LL library is not used

## No unit tests

All code is platform-specific (hardware register access). Testing is done on the target
board; see `docs/EXAMPLE1.md` section 10 for the on-board test checklist.

## Monorepo note

The target-injection is in `CMakeLists.txt` of this directory (`add_subdirectory()` from the product). The ARM
toolchain cmake and the presets are in `cmake/` at the repo root; on submodule extraction they stay with the
products.
