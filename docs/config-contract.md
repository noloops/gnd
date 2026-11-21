# Config-Contract

`gnd` inkludiert Header aus dem Verzeichnis `config/` der Applikation. Die Library wird deshalb pro Applikation gebaut:

```cmake
set(PROJECT_COMMON my_app)                       # Target, das config/ im Include-Pfad hat
add_subdirectory(<pfad-zu-gnd> gnd)              # fuegt die gnd-Quellen zu ${PROJECT_COMMON} hinzu
```

Vorlagen: [projects/pc_basic/config](../projects/pc_basic/config) (Applikation) und [projects/gnd_tests/config](../projects/gnd_tests/config) (Unit-Tests von gnd).

## Pflicht-Header

| Header | Inhalt | Anforderungen |
|---|---|---|
| `config/ErrorId.h` | `enum class config::ErrorId : std::uint32_t` | Fehler-Codes für den `Status`: `None` (= 0), `Unknown` und die Fehler der Applikation. Unsigned, 32 Bit. |
| `config/ScopeId.h` | `enum class config::ScopeId` | Scopes der Asserts; mindestens `GndScope`, `GndDispatcherScope`, `GndStatusScope` (siehe unten). Mit kojin zusätzlich `KojinScope`, siehe [kojin](../extern/kojin/README.md). Mit minerva-h533 zusätzlich `RalScope` (siehe unten). |
| `config/ModuleId.h` | `enum class config::ModuleId : std::uint16_t` | Empfänger von Messages und Signalen. Unsigned, 16 Bit. In den Beispielen generiert von [kojin](../extern/kojin/README.md). |
| `config/SignalId.h` | `enum class config::SignalId : std::uint16_t` | Signale für den `BipSignalBuffer`; auch als zweites Argument von 2×16-Bit-Asserts verwendbar. Unsigned, 16 Bit. |

Optional, aber empfohlen:

| Header | Inhalt |
|---|---|
| `config/TypeIds.h` | Registrierung der Message-Typen (`gnd::TypeIdOf<T>`) und Trait `config::Accepts<ModuleId, T>` (welches Modul welche Message annimmt). Pflicht, sobald `gnd/RawMsg.h` verwendet wird: `makeRawMsg<kReceiver>()` prüft damit den Receiver zur Compile-Zeit, siehe [receiver-check.md](receiver-check.md). In den Beispielen generiert von kojin. |
| `config/Messages.h` | Bindet alle Message-Header der Applikation ein, von Hand gepflegt. gnd verwendet ihn nicht; er ist eine Konvention von kojin: Nur das generierte `MsgDispatch.cpp` bindet ihn ein, siehe [kojin](../extern/kojin/README.md). |

## ErrorIds und AssertIds

Zwei strikt getrennte Konzepte:

- **`config::ErrorId`:** erwartete Laufzeitfehler, die im `Status` über Modulgrenzen wandern. Sie stehen an einem Ort für die ganze Applikation.
- **AssertIds:** fatale Programmierfehler. Jeder Bereich bzw. jedes Modul definiert in einem eigenen Header sein AssertId-Enum und seine Assert-Funktionen, jeweils mit Modul-Präfix und eigenem Scope (z.B. `AppAsserts.h` mit `AppAssertId` und `app_assert`).

### Asserts von gnd

[extern/gnd/src/gnd/GndAsserts.h](../extern/gnd/src/gnd/GndAsserts.h):

| Funktion | Scope (`config::ScopeId`) | `arg` im Hook | Ausgelöst von |
|---|---|---|---|
| `gnd_assert(bool, gnd::GndAssertId)` | `GndScope` | `AssertId` | `MessageBuffer`, siehe unten |
| `gnd_status_assert(bool, config::ErrorId)` | `GndStatusScope` | betroffene `ErrorId` | `~Status()` ohne `ackError()` (meldet den aktuellen Fehler, ggf. `None`) |
| `gnd_dispatcher_assert(bool, config::ModuleId, TypeId)` | `GndDispatcherScope` | Empfänger (obere 16 Bit) und TypeId des Elements (untere 16 Bit) | `dispatch<T>()`: TypeId oder Grösse des Elements passt nicht zu `T` |

Ebenfalls in `GndAsserts.h`:

| `gnd::GndAssertId` | Ausgelöst von |
|---|---|
| `BufferReleaseWithoutPeek` (1) | `MessageBuffer::release()` ohne vorheriges erfolgreiches `peek()` |
| `BufferMessageTooLarge` (2) | `MessageBuffer::push()`: Die Message hätte selbst im leeren Speicher keinen Platz (z.B. Speichergrösse 0) |
| `TimerNotOwned` (3) | `timer::TimeoutManager::start()`/`stop()`: Der laufende Timer gehört zu einem anderen `TimeoutManager` |
| `TimerDurationTooLong` (4) | `timer::TimeoutManager::start()`: Dauer grösser als `TimeoutManager::kMaxDuration` (2^31 − 1 Ticks) |
| `TimerDestroyedWhileRunning` (5) | `timer::TimerBase::~TimerBase()`: Timer wurde zerstört, während er noch läuft |
| `IdleGuardExhausted` (6) | `buffer::IdleManager`: mehr als 32 Guards (Buffer) gleichzeitig an einem Manager |

Fehlt ein benötigter Scope in `config::ScopeId`, gibt es einen Compile-Fehler.

### Asserts des Register Access Layers (ral)

`ral` (in `extern/minerva-h533/extern/ral-stm32h5/extern/ral`) kennt gnd nicht: Es deklariert nur den Hook
`ral::ral_assert_failed(ral::RalAssertId)` in `ral/Errors.h`. minerva-h533 definiert ihn
(`RalAssert.cpp`) und gibt ihn an `core_assert_hook()` weiter. Wer minerva-h533 verwendet, braucht deshalb den
Scope `RalScope` in `config::ScopeId`.

| Funktion | Scope (`config::ScopeId`) | `arg` im Hook | Ausgelöst von |
|---|---|---|---|
| `ral::ral_assert_failed(ral::RalAssertId)` | `RalScope` | `RalAssertId` | `ValueOutOfRange` (1): `Bits<E>::set<T>(value)` mit einem Wert zur Laufzeit, der nicht ins Feld passt |

Alle anderen Fehler von `ral` sind Compile-Fehler (`static_assert`).

### Eigene Asserts eines Moduls

```cpp
// sensor/SensorAsserts.h
namespace sensor {
    enum class SensorAssertId : std::uint32_t { InvalidChannel = 1U, NotInitialized = 2U };

    inline void sensor_assert(bool const condition, SensorAssertId const assertId) noexcept {
        gnd::internal::core_assert(condition, config::ScopeId::SensorScope, assertId);
    }
}
```

## Link-Zeit-Implementierungen

Zusätzlich zu den Config-Headern liefert die Applikation genau eine Implementierung für jeden der folgenden Punkte, jeweils in einer eigenen `.cpp`-Datei. Fehlt eine, gibt es einen Link-Fehler.

Vorlagen: [AssertHook.cpp](../projects/pc_basic/AssertHook.cpp), [CriticalSection.cpp](../projects/pc_basic/CriticalSection.cpp) und [SimulatedTick.cpp](../projects/pc_basic/SimulatedTick.cpp) im Example; in den Tests [TestAssertHook.cpp](../extern/gnd/tests/support/TestAssertHook.cpp), [CriticalSectionMock.cpp](../extern/gnd/tests/support/CriticalSectionMock.cpp) und [TickMock.cpp](../extern/gnd/tests/support/TickMock.cpp).

### Assert-Hook

Die Applikation definiert genau einmal:

```cpp
namespace gnd::internal {
    [[noreturn]] void core_assert_hook(config::ScopeId scopeId, std::uint32_t arg) noexcept;
}
```

- Die Funktion darf **nicht zurückkehren**: Reset, Endlosschleife, Fehlerspeicher schreiben und neu starten, …
- `scopeId` sagt, wie `arg` zu lesen ist: ein 32-Bit-Wert (AssertId bzw. ErrorId) oder zwei 16-Bit-Werte (obere 16 Bit = erstes Argument).
- Sie wird ggf. innerhalb einer gesperrten `CriticalSection` aufgerufen.

### gnd::CriticalSection

Die RAII-Klasse ist im Framework deklariert ([extern/gnd/src/gnd/CriticalSection.h](../extern/gnd/src/gnd/CriticalSection.h)) und hat bewusst keine Member. Die Applikation definiert Konstruktor und Destruktor:

```cpp
#include "gnd/CriticalSection.h"

namespace gnd {
    CriticalSection::CriticalSection() noexcept { /* sperren */ }
    CriticalSection::~CriticalSection() { /* entsperren */ }
}
```

Anforderungen:

1. **Verschachtelbar:** Erst das letzte Entsperren stellt den ursprünglichen Zustand wieder her. Da die Klasse keine Member hat, liegt der Zustand statisch in der Implementierung, z.B. als Verschachtelungszähler und gesicherte PRIMASK. Auf einem Single-Core braucht das keine Atomics, weil der Zähler nur bei gesperrten Interrupts verändert wird.
2. **Barrier:** Sperren und Entsperren wirken als Compiler-/Memory-Barrier. Die CMSIS-Intrinsics `__disable_irq()`/`__set_PRIMASK()` erfüllen das.
3. **Kurz:** `BipMsgBuffer::push()` hält die Sperre während des Kopierens der Message. Die Sperrdauer ist also proportional zur Message-Grösse.

Beispiel Cortex-M:

```cpp
namespace {
    std::uint32_t g_nesting {0U};
    std::uint32_t g_savedPrimask {0U};
}

namespace gnd {
    CriticalSection::CriticalSection() noexcept {
        std::uint32_t const primask {__get_PRIMASK()};
        __disable_irq();
        if (g_nesting == 0U) {
            g_savedPrimask = primask;
        }
        ++g_nesting;
    }

    CriticalSection::~CriticalSection() {
        --g_nesting;
        if (g_nesting == 0U) {
            __set_PRIMASK(g_savedPrimask);
        }
    }
}
```

### gnd::timer::getTick (nur bei Verwendung der Timer)

```cpp
namespace gnd::timer {
    Tick getTick() noexcept;   // Tick = std::uint32_t, 1 Tick = 1 ms
}
```

- **Monoton steigend, modulo 2^32:** Der Überlauf nach ca. 49,7 Tagen ist erlaubt; der `TimeoutManager` rechnet überlaufsicher.
- **Typische Quelle:** ein Zähler, den der SysTick-Interrupt hochzählt, oder direkt das Zählerregister eines freilaufenden 32-Bit-Timers mit 1 kHz. example1 zählt im 1-ms-Update-Interrupt von TIM2 einen Software-Zähler hoch (`minerva::drv::TickTimer`). Das Lesen eines 32-Bit-Werts ist auf Cortex-M atomar.
- **Nur nötig, wenn `gnd::timer` verwendet wird.** Sonst übernimmt der Linker `TimeoutManager.cpp` nicht, und der Hook muss nicht definiert sein.

## Message-Typen (TypeIds)

```cpp
// config/TypeIds.h
#include "gnd/TypeId.h"

namespace messages {
    struct TemperatureMeasured;   // Vorwaertsdeklaration genuegt
    struct ButtonPressed;
}

namespace gnd {
    template <>
    struct TypeIdOf<messages::TemperatureMeasured> final {
        static constexpr TypeId kValue {1U};
    };
    template <>
    struct TypeIdOf<messages::ButtonPressed> final {
        static constexpr TypeId kValue {2U};
    };
}
```

- **Die Eindeutigkeit der IDs wird nicht automatisch geprüft und muss deshalb streng reviewt werden:**
  - Alle Typen werden an genau einem Ort registriert (`config/TypeIds.h`).
  - Die IDs werden in aufsteigender Reihenfolge vergeben, jede genau einmal.
  - Die Id 0 ist reserviert; `makeRawMsg()` und `dispatch()` weisen sie beim Kompilieren ab.
- Im `switch (element.typeId)` des Consumers lautet ein Case-Label `case gnd::TypeIdOf<T>::kValue:`. `TypeId` ist ein opakes Enum (`enum class TypeId : std::uint16_t {}`); Werte werden per `TypeId {n}` bzw. `kValue {n}` vergeben.
- Messages müssen trivial kopierbar und standard-layout sein. `makeRawMsg()` und `dispatch()` prüfen das per `static_assert`. `TypeId` selbst kann auch für andere Typen verwendet werden.
- Message-PODs erben nicht voneinander. Sonst kann `handleMsg(Basis const&)` stillschweigend für eine abgeleitete Message gewählt werden, und Compiler warnen davor nicht.
- Die Header mit den Message-Definitionen müssen `config/TypeIds.h` inkludieren, damit die Registrierung überall sichtbar ist. Fehlt sie, gibt es einen Compile-Fehler, kein stilles Fehlverhalten.
- Wird der Sender einer Message benötigt, gehört er als Feld in die Message (`ModuleId` im Header bezeichnet den Empfänger).

## Dispatcher und Treiber (extern/minerva, extern/minerva-h533)

Beide Bausteine gehören nicht zu gnd, verwenden aber denselben Config-Mechanismus. Vorlage: [projects/example1](../projects/example1).

- **`config/ModuleId.h`:** Treiber adressieren den Empfänger ihrer Messages mit `config::ModuleId` (z.B. `ExtiInput::Config`, `Uart`).
- **`config/TypeIds.h`:** registriert zusätzlich die Treiber-Messages aus [DriverMsgs.h](../extern/minerva/src/minerva/DriverMsgs.h) (`minerva::InputChanged`, `minerva::SerialRx`). `DriverMsgs.h` inkludiert `config/TypeIds.h`; fehlt die Registrierung, gibt es einen Compile-Fehler.
- **Link-Zeit-Implementierung:** Die Applikation definiert genau einmal

  ```cpp
  namespace minerva {
      void Dispatcher::sendRawMsg(gnd::RawMsg const& rawMsg) noexcept;
  }
  ```

  Sie verteilt die Message anhand von `rawMsg` an die Queue des Empfängers (example1: nach `ModuleId`-Bereich auf High- bzw. Low-Prio). Die Funktion hat keinen Rückgabewert (fire and forget); einen Überlauf oder einen unbekannten Empfänger behandelt die Applikation selbst (zählen bzw. Assert). Sie wird auch aus Interrupts aufgerufen und muss deshalb interruptfest sein.
