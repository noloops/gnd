# minerva

Platform-independent code shared by the products of the Minerva product family: the interface between drivers and
the application message bus, and small helpers.

Scope of the layers: gnd is general and minimal; minerva and minerva-h533 are shared within the
product family; everything else is product-specific. Code that more than one product of the family needs goes here,
not into gnd.

## This directory

This is the root of the **future `minerva` git submodule**. Header-only.

## Contents

```
minerva/
├── src/
│   └── minerva/
│       ├── Dispatcher.h       ← sendMsg<T>() → sendRawMsg(), sendSignal(); both defined by the application
│       ├── DriverMsgs.h       ← POD messages sent by driver callbacks (InputChanged, SerialRx)
│       └── UniqueEnumQueue.h  ← FIFO for a fixed set of enum values, each queued at most once
└── tests/                     ← unit tests, built by projects/minerva_tests
```

## Include path convention

Add `<repo-root>/src/` to the include path:

```cpp
#include "minerva/Dispatcher.h"
#include "minerva/DriverMsgs.h"
#include "minerva/UniqueEnumQueue.h"
```

## Dependencies

- `gnd/RawMsg.h` (from gnd), for `Dispatcher.h`
- `config/ModuleId.h`, `config/SignalId.h` and `config/TypeIds.h` from the application (config-contract), for
  `Dispatcher.h` and `DriverMsgs.h`
- `UniqueEnumQueue.h` has no dependencies.

`DriverMsgs.h` includes `config/TypeIds.h` so the application registers the TypeIds of the
driver messages. If the registration is missing, the compiler reports a missing specialisation.

## Link-time hooks

The application defines `Dispatcher::sendRawMsg()` once, routing the message to the
appropriate buffer based on the receiver (link-time polymorphism).

Applications that use signals also define `Dispatcher::sendSignal(receiver, signal)`, routing the
signal to the `SignalBuffer` of the receiver's context. The receiver is a runtime value (e.g. the
module that owns a bus), so there is no compile-time check; the receiver asserts in `handleSignal()`.

## Tests

`projects/minerva_tests` builds the tests in `tests/` (PC, GoogleTest). `Dispatcher.h` and `DriverMsgs.h` need the
config contract of an application and are tested there.
