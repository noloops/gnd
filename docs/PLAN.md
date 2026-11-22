# gnd – Plan für die erste Ausbaustufe

## 1. Ziel und Rahmen

`gnd` ist ein platform-unabhängiges Framework für Bare-Metal-Firmware. Leitsatz: **Einfachheit über alles.** Das Framework braucht keine GUI-Tools und keine Code-Generatoren; alles ist reviewbarer C++-Code bzw. Config-Header. Die erste Ausbaustufe umfasst:

1. Asserts (ID-basiert, ohne Makros)
2. `Status` als Ersatz für Exceptions
3. Typ-IDs für POD-Typen
4. `BipMsgBuffer`: ein BIP-Buffer, der Messages (als `RawMsg`) samt internem Header puffert
5. Einen Dispatch-Helper, der ein Element aus dem Buffer per Konvention an `handler.handleMsg(T const&)` übergibt

Geplant für später: ein einfacherer Buffer nur für Enums ohne Payload. Er teilt sich `BufferState` mit dem `BipMsgBuffer`. (Erledigt: `gnd::buffer::SignalBuffer`.)

**Rahmenbedingungen (entschieden):**

| Thema | Entscheidung |
|---|---|
| Regelwerk | MISRA C++:2023 (schliesst AUTOSAR C++14 ein), Sprachstandard C++17. Abweichungen werden nach *MISRA Compliance:2020* dokumentiert. |
| Statische Analyse | Axivion als Referenz; lokal zusätzlich die Warnungen von Clang und GCC mit `-Werror` (`cmake/Warnings.cmake`), Sanitizer (ASan, UBSan) und clang-tidy |
| Namespace | `gnd` (gnd = Erdung, das Fundament). |
| Plattform | Vorerst nur PC (Unit-Tests und Examples). Plattformspezifisches (z.B. IRQ-Sperre) bleibt in der Applikation. Später evtl. ein Nucleo-Example. |
| Build / Test | CMake (≥ 3.28) + Ninja, GoogleTest per `FetchContent`; Asserts werden mit Death-Tests geprüft |
| Compiler (PC) | Clang 22 im Devcontainer (bis 2026-11 MSVC 17.14). Keine compilerspezifischen Konstrukte im Framework: Anwender dürfen andere Compiler verwenden, auch MSVC. |
| Fehler-IDs | Strikt getrennt: `config::ErrorId` (Laufzeitfehler im `Status`, zentral für die Applikation) und AssertIds (Programmierfehler, pro Modul mit eigenem Scope und eigenen `<modul>_assert`-Funktionen, z.B. `app_assert`). gnd hat `gnd::GndAssertId` und die Scopes `GndScope`, `GndStatusScope`, `GndDispatcherScope`. |
| Status | Übergabe als `Status&`; Kaskaden-Pattern mit Early-Return (siehe 4.2). Ein zweiter Fehler wird ignoriert, der erste bleibt erhalten. Prüfpflicht per Destruktor-Assert, Copy und Move sind verboten. |
| Buffer-Rückgabe | Gemeinsames Enum `BufferState` für alle Buffer: `Ok`, `Warning` (fix ab 50 % Füllstand), `Full` |
| `ModuleId` | Bezeichnet den **Empfänger**. Wird der Sender gebraucht, legt man ihn manuell in den Message-POD. |
| Buffer-Speicher | `BipMsgBuffer` ist **kein** Klassen-Template; nur der Konstruktor ist ein Template. `push()` nimmt eine `RawMsg`. Der Speicher wird als `std::array&` übergeben, maximal 64 KiB. |
| Nebenläufigkeit | Keine Atomics. Eine gemeinsame RAII-Sperre `gnd::CriticalSection` für alle Buffer; Konstruktor und Destruktor liefert die Applikation (Link-Zeit-Polymorphie). Mehrere Producer, ein Consumer pro Buffer. |
| Dispatch | Konvention vor Konfiguration: `handleMsg(T const&)`, Handler-Klasse als Template-Parameter, kein Interface, keine Hilfs-Templates. Der `switch` liegt bei der Applikation. |
| Deviations | `CopyBytes` (`memcpy`) wird als **exemplarische Deviation** DEV-001 vollständig dokumentiert und dient als Vorlage für weitere Deviations. Weitere Deviations nur bei Bedarf. |
| Allgemein | Keine dynamische Allokation, keine Exceptions, kein RTTI, keine virtuellen Funktionen im Framework-Code |

### 1.1 Nicht-Ziele

Diese Punkte gehören bewusst **nicht** zum Framework. Damit wird verhindert, dass es schleichend zu einem grossen Framework wächst:

- kein Scheduler, kein Event-Loop, kein Modul-Lebenszyklus
- kein Routing: Wer welchen Buffer liest und wie `ModuleId` ausgewertet wird, entscheidet die Applikation
- keine Code-Generierung und keine grafischen Modelle; Config besteht aus handgeschriebenen Headern
- keine plattformspezifischen Treiber oder HAL-Abstraktionen
- keine Serialisierung interner Messages und kein transparentes Remoting (siehe 1.2)
- keine Unterstützung für RTOS und Linux; gnd ist ausschliesslich für Bare-Metal

Neue Bausteine kommen nur hinzu, wenn sie einzeln verständlich, einzeln testbar und ohne die anderen nutzbar sind.

### 1.2 Designprinzipien

| Prinzip | Begründung |
|---|---|
| **Routing liegt in der Applikation.** | Produkte können es auf maximale Performance oder DoS-Schutz zuschneiden (eigene Buffer, `ModuleId`-Bereiche pro Kontext). |
| **Interne Messages werden nie serialisiert.** | Sender und Empfänger teilen Compiler, ABI und Version. Serialisierung kostet Laufzeit und Code und führt Fehlerpfade ein, die intern nicht auftreten dürfen. Eine Message ist ein trivial kopierbarer POD (`makeRawMsg()` prüft das beim Kompilieren). Zeiger auf Stack-Daten in Messages sind im Review zu verhindern. |
| **Externe Kommunikation ist aus Applikationssicht explizit.** | Nur interne Messages sind fire-and-forget. Wer nicht weiss, ob ein `send` intern oder extern geht, kann Fehler nicht behandeln. Externe Kommunikation hat ein eigenes API mit Fehlerrückgabe und einen eigenen Codec; ein POD wird nie roh auf eine Schnittstelle geschrieben. |
| **Genau eine Implementierung pro Hook und Binary.** | `CriticalSection`, `getTick`, Assert-Hook und `sendRawMsg` werden zur Link-Zeit gebunden. Das ist eindeutig, ohne Virtuals und statisch analysierbar. Tests sind eigene Executables mit Mock-Implementierungen. |
| **Config-Inversion.** | Die Applikation stellt `config/` bereit (siehe [config-contract.md](config-contract.md)). Das ist bei Bare-Metal üblich und der einzige Weg, Konfiguration ohne Laufzeitkosten einzubringen. |
| **Der PSAL ist produktspezifisch und minimal.** | Er bildet nur die benötigte Funktionalität ab. Statische Konfiguration gehört nicht ins Interface, sondern geht über eine generische `init`-Methode. Die plattformspezifischen Treiberbibliotheken stehen hinter dem PSAL und brauchen kein gemeinsames Interface. |
| **Kein Konsens-Zwang.** | gnd liefert Bausteine, mit denen Firmware mit maximal zwei Task-Prioritäten gebaut wird. Ein wiederverwendbares Pseudo-RTOS kann darauf aufbauen, ist aber nicht Teil von gnd. Die Bausteine sind auch ohne den statischen Dispatcher einsetzbar. |
| **Gleicher Massstab für das Framework.** | Das Framework wird selbst gegen MISRA C++:2023 geprüft. Es ist nicht von der statischen Analyse ausgenommen und gilt nicht als SOUP. Abweichungen werden als Deviation-Records geführt (siehe [misra-deviations.md](misra-deviations.md)). |

Ergänzende Funktionen (Math, Crypto, Bit- und Byte-Utilities, Strings, Framing) gehören in eigene, kleine Libraries, die bei Bedarf an gnd hängen und nicht in gnd selbst.

---

## 2. Analyse des Ist-Zustands

Das Repo enthält ein Grundgerüst (`lib/gnd/*`, `src/config/*`). **Keine der Dateien kompiliert derzeit.** Es gibt kein Build-System und keine Tests.

### 2.1 Compile-Fehler

| Datei | Problem |
|---|---|
| [lib/gnd/TypeId.h](../lib/gnd/TypeId.h) | `static_assert(... <T>)`: `T` ist nicht definiert (gemeint ist `TypeId`) |
| [lib/gnd/internal/AssertHandler.h](../lib/gnd/internal/AssertHandler.h) | 2-Arg-Overload verwendet `T` statt `T1`/`T2`; schliessende Klammer beim `core_assert_hook`-Aufruf fehlt |
| [lib/gnd/PkgAssert.h](../lib/gnd/PkgAssert.h) | `core_assert` liegt in `gnd::internal`, der Aufruf ist unqualifiziert (ADL findet ihn nicht, da die Argumente aus `config::` stammen) |
| [lib/gnd/Status.h](../lib/gnd/Status.h) | Ternary unvollständig (`? Unknown;`, der `:`-Zweig fehlt); `gnd_assert(m_checked)` ohne `ErrorId` |
| `src/config/*Id.h` | Nach jeder `enum class`-Definition fehlt das `;` |

### 2.2 Logik- und Designprobleme

- **Status:**
  - Copy und Move sind implizit erlaubt, eine Kopie verdoppelt bzw. umgeht die Prüfpflicht.
  - `clearError(errorId)` hat einen unbenutzten Parameter.
  - `setError` überschreibt einen vorhandenen Fehler stillschweigend. Neu soll das zu einem Assert führen.
- **TypeId:**
  - Der Konstruktor ist nicht `explicit` (AUTOSAR A12-1-4 / MISRA 15.1.3).
  - Der Parameter `id` verdeckt das Member `id`.
  - Es wird `uint16_t` statt `std::uint16_t` verwendet; `<cstdint>` garantiert nur `std::`.
  - Es fehlen Vergleichsoperatoren.
- **TypeIds.h:** Die Registrierung über **explizite Spezialisierung eines Funktions-Templates** verstösst gegen MISRA C++:2023 Rule 17.8.1 / AUTOSAR A14-8-2. Ersatz: ein Klassen-Template-Trait (siehe 4.3). Ausserdem werden die Literale `12`/`100` implizit von `int` konvertiert (MISRA 7.0.x); Suffix `U` und explizite Konstruktion verwenden.
- **Abhängigkeitsrichtung:** `lib/` inkludiert `config/…` aus der Applikation. Dieses „Config-Injection per Include-Pfad“-Muster ist gewollt. Es wird als **Config-Contract** dokumentiert, und Tests und Examples bekommen je ein eigenes `config/`-Verzeichnis.
- **Kleinkram:**
  - Die Header-Includes sind uneinheitlich (`"PkgAssert.h"` vs. `"gnd/…"`).
  - `#include <type_traits>` steht auch dort, wo es nicht gebraucht wird.
  - Dateien haben CRLF-Zeilenenden, es gibt aber keine `.gitattributes`/`.editorconfig`/`.clang-format`.
  - Lokal ist `master` ausgecheckt, der Hauptbranch heisst `main`.
  - Die Änderung `events` → `messages` in `TypeIds.h` ist noch nicht committet.

---

## 3. Ziel-Struktur

```
CMakeLists.txt
CMakePresets.json             # je Projekt: cmake/presets/host.json (Clang) bzw. nucleo.json (arm-none-eabi)
cmake/Warnings.cmake
.clang-format  .clang-tidy  .editorconfig  .gitattributes
extern/gnd/src/gnd/
    CriticalSection.h         # RAII-Sperre ohne Member; Konstruktor/Destruktor liefert die Applikation
    Dispatch.h                # dispatch<TMsg>(RawMsg, handler), dispatch(TimeoutElement, handler)
    GndAsserts.h            # GndAssertId, gnd_assert, gnd_status_assert, gnd_dispatcher_assert
    Status.h
    TypeId.h                  # TypeId (struct), TypeIdOf<T>
    buffer/                   # namespace gnd::buffer
        BufferState.h         # enum class BufferState { Ok, Warning, Full } – fuer alle Buffer
        BipMsgBuffer.h / .cpp # nicht-Template-Klasse; push(RawMsg), peek(RawMsg&), release()
        BipSignalBuffer.h / .cpp  # Signale (receiver + SignalId) ohne Payload, Ringpuffer, pop()
    internal/
        AssertHandler.h
        CopyBytes.h           # statische Klasse, memcpy privat, Zugriff per friend -> exemplarische Deviation DEV-001
    timer/                    # namespace gnd::timer
        Tick.h                # Tick, getTick() (Link-Zeit-Hook)
        Timer.h               # TimerId, TimerBase (Listenelement mit Soll-Zeit), Timer<TId>
        TimeoutElement.h      # receiver + timerId eines abgelaufenen Timers
        TimeoutManager.h / .cpp   # start, stop, nextTimeout(now); speichert nur die Listen-Wurzel
tests/
    config/                   # Test-Konfiguration (ErrorId, ScopeId, ModuleId, TypeIds …)
    support/TestAssertHook.cpp     # gibt Scope/Arg auf stderr aus, dann std::_Exit()
    support/CriticalSectionMock.cpp  # Test-Implementierung der CriticalSection (zaehlt Lock/Unlock)
    AssertTest.cpp  StatusTest.cpp  TypeIdTest.cpp  BipMsgBufferTest.cpp  RawMsgTest.cpp  DispatchTest.cpp
projects/pc_basic/
    config/                   # heutiges src/config wandert hierher
    Messages.h  Controller.h  main.cpp  AssertHook.cpp  CriticalSection.cpp
docs/
    PLAN.md
    config-contract.md        # was die Applikation bereitstellen muss
    misra-deviations.md       # Deviation-Records nach MISRA Compliance:2020
```

- Das Framework wird als **statische Library** gebaut, nicht header-only. Sie wird mit dem `config/`-Include-Pfad der jeweiligen Applikation kompiliert. Pro Executable gibt es genau eine Config; ein gemischtes Linken verschiedener Configs ist nicht vorgesehen.
- Include-Konvention: `#include "gnd/Status.h"`, Header-Guards `GND_STATUS_h` (MISRA: keine `#pragma once`).
- **Namenskonventionen** (per clang-tidy `readability-identifier-naming` geprüft, soweit möglich):
  - Member: `m_` (`m_capacity`)
  - Zeiger: Präfix `p` (`pData`, `pNode`), bei Membern `m_p` (`m_pStorage`, `m_pNext`). Zeiger erhalten nie ein `k`. Für `m_p` gibt es keine clang-tidy-Option, das prüft das Review.
  - Benannte Konstanten (`constexpr`, `static const`, in Namespace, Klasse oder Funktion): Präfix `k` (`kMaxDuration`, `kValue`, `kId`). Lokale `const`-Variablen und `const`-Parameter erhalten kein `k`.
  - Klassen und Typen: CamelCase; Assert-Funktionen mit Modul-Präfix in snake_case (`gnd_assert`).

---

## 4. Komponenten-Design

### 4.1 Asserts

- `internal::core_assert_hook(config::ScopeId, std::uint32_t)` ist `[[noreturn]]` und wird **von der Applikation definiert** (Link-Zeit-Hook).
  - **Tests:** Der Hook schreibt Scope und Arg auf `stderr` und ruft `std::abort()` auf. Geprüft wird mit `EXPECT_DEATH(…, "ErrorId=…")`.
    - Ein werfender Hook funktioniert *nicht*: Asserts stecken in `noexcept`-Funktionen und im Destruktor von `Status` (implizit `noexcept`). Eine Exception dort führt direkt zu `std::terminate`.
    - Death-Tests brauchen keine Sonderbehandlung im Produktionscode. Nachteil: Auf Windows startet jeder Death-Test einen eigenen Prozess und ist entsprechend langsamer.
  - **Example:** wie im Test, Ausgabe und `std::abort()`.
- Es gibt zwei Packing-Varianten:
  - 1 × 32 Bit (Enum, z.B. `AssertId` oder `ErrorId`)
  - 2 × 16 Bit (Enums oder `std::uint16_t`, z.B. `ModuleId` + `TypeId::id`)

  Beide sind per `static_assert` auf Typ (vorzeichenlos) und Grösse geprüft.
- **AssertIds und ErrorIds sind strikt getrennt:**
  - `config::ErrorId` enthält erwartete Laufzeitfehler für den `Status`, zentral für die ganze Applikation.
  - AssertIds stehen für fatale Programmierfehler. Jeder Bereich bzw. jedes Modul definiert in einem eigenen Header (z.B. `AppAsserts.h`) sein AssertId-Enum mit Modul-Präfix (`AppAssertId`) und seine Assert-Funktionen mit Modul-Präfix (`app_assert`) und eigenem Scope (`config::ScopeId`). Eindeutige Namen statt überall `pkg_assert`: Im Code ist ohne Kontext erkennbar, welcher Assert gemeint ist, er ist per grep auffindbar, und es gibt keine Überraschungen durch Argument-abhängige Namenssuche.
- **Asserts von gnd** (`gnd/GndAsserts.h`, Funktionen statt Makros, MISRA 19.0.2):

  | Funktion | Scope | `arg` |
  |---|---|---|
  | `gnd_assert(bool, gnd::GndAssertId)` | `GndScope` | `AssertId` (`BufferReleaseWithoutPeek`, `BufferMessageTooLarge`) |
  | `gnd_status_assert(bool, config::ErrorId)` | `GndStatusScope` | betroffene `ErrorId` |
  | `gnd_dispatcher_assert(bool, config::ModuleId, TypeId)` | `GndDispatcherScope` | Empfänger (oben) + TypeId (unten) |

  Die drei Scopes muss `config::ScopeId` enthalten (Config-Contract).
- Asserts sind immer aktiv; eine Abschaltung ist bewusst nicht vorgesehen.

### 4.2 Status

```cpp
class Status final {
public:
    Status() noexcept = default;
    ~Status();                                     // gnd_status_assert(m_checked, m_errorId)
    Status(Status const&) = delete;                // Copy und Move per = delete gesperrt
    Status& operator=(Status const&) = delete;
    Status(Status&&) = delete;
    Status& operator=(Status&&) = delete;

    void setError(config::ErrorId errorId) noexcept;   // nur wenn noch kein Fehler gesetzt ist (erster Fehler bleibt); None -> Unknown; m_checked = false
    void clearError() noexcept;                         // m_errorId = None; m_checked = false (muss erneut geprüft werden)
    [[nodiscard]] bool hasError() const noexcept;      // prüft NICHT ab (setzt m_checked nicht)
    [[nodiscard]] config::ErrorId ackError() noexcept; // setzt m_checked
};
```

**Kaskaden-Pattern** (ersetzt Exceptions):

```cpp
void readSensor(Status& status, std::uint16_t& value) {
    if (status.hasError()) { return; }          // Zustand bleibt unverändert, Out-Werte irrelevant
    ...
    if (timeout) { status.setError(config::ErrorId::SensorTimeout); return; }
    value = raw;
}

void process(Status& status) {
    if (status.hasError()) { return; }
    std::uint16_t value {0U};
    readSensor(status, value);
    filter(status, value);                      // tut nichts, wenn readSensor fehlschlug
    store(status, value);
}

// Aufrufer ganz oben:
Status status {};
process(status);
if (status.ackError() != config::ErrorId::None) { ... }
```

- **Konventionen:**
  - `Status&` ist immer der **erste** Parameter, damit das Pattern im Code sofort erkennbar ist.
  - Jede Funktion mit `Status&` beginnt mit dem Guard.
- **Erster Fehler bleibt erhalten:** Ist bereits ein Fehler gesetzt, ändert `setError()` nichts. Ein vergessener Guard ist damit harmlos; die ursprüngliche Ursache geht nicht verloren. Ein Assert wäre strenger, würde aber auf selten durchlaufenen Fehlerpfaden im Feld zum Reset führen.
- **Early-Return und MISRA:** Die Single-Exit-Regel aus MISRA C++:2008 (6-6-5) ist in MISRA C++:2023 nicht mehr enthalten, der Guard ist also konform. Das muss gegen die Axivion-Regelkonfiguration verifiziert werden; ein eventuell aktiver AUTOSAR-Regelsatz wäre hier relevant.
- **Tests:**
  - Destruktor-Assert ohne `ackError` (auch ohne Fehler)
  - zweiter Fehler wird ignoriert (auch nach `ackError()`)
  - `setError(None)` → `Unknown`
  - nach `clearError` erneute Prüfpflicht und neuer Fehler erlaubt
  - Kaskade über drei Ebenen
  - `static_assert` auf nicht kopier- und nicht verschiebbar

### 4.3 Typ-IDs

```cpp
namespace gnd {
    enum class TypeId : std::uint16_t {};             // opakes Enum (wie std::byte), keine Enumeratoren

    template <typename T> struct TypeIdOf;               // primär: undefiniert -> Compile-Fehler
}

// in config/TypeIds.h (Applikation):
namespace gnd {
    template <> struct TypeIdOf<messages::MessageA> final { static constexpr TypeId kValue {1U}; };
    template <> struct TypeIdOf<messages::MessageB> final { static constexpr TypeId kValue {2U}; };
}
```

- **Opakes Enum:** Werte werden per Listen-Initialisierung vergeben (`TypeId {12U}`, ohne Cast). Vergleiche und Case-Labels brauchen keine Hilfsmittel: `switch (element.typeId) { case TypeIdOf<T>::kValue: … }`. Als Enum passt die `TypeId` direkt in den 2×16-Bit-Assert (`gnd_dispatcher_assert`).
- **MISRA:** Meines Wissens ist das unter MISRA C++:2023 zulässig (Scoped Enum mit explizitem Basistyp, Listen-Initialisierung ohne Cast). Die AUTOSAR-Regel A7-2-1 (nur Enumerator-Werte) würde anschlagen; das ist relevant, falls Axivion noch AUTOSAR-Regeln prüft.
- **MSVC-Warnung C4063** („case ist kein gültiger Wert der Enumeration“) schlägt bei jedem `switch` über ein opakes Enum an; wer gnd mit MSVC baut, schaltet sie ab (`/wd4063`, so bis 2026-11 in `cmake/Warnings.cmake`). GCC und Clang warnen hier nicht.
- **Die Eindeutigkeit wird nicht automatisch geprüft.** Eine Typliste würde nur helfen, wenn man daran denkt, jeden Typ auch dort aufzuführen. Stattdessen gilt, streng zu reviewen: alle Typen an genau einem Ort registrieren, IDs aufsteigend vergeben.
- **Die Id 0 ist reserviert** (`TypeId {}` = keine Id, z.B. in einer leeren `RawMsg`). `makeRawMsg()` und `dispatch<T>()` weisen einen mit 0 registrierten Typ per `static_assert` ab.
- `TypeId` ist nicht auf PODs beschränkt. Die POD-Prüfung (`std::is_trivially_copyable_v` und `std::is_standard_layout_v`) steht dort, wo sie nötig ist: in `makeRawMsg()` und `dispatch<T>()`.

### 4.4 BufferState (`gnd::buffer`)

```cpp
enum class [[nodiscard]] BufferState : std::uint8_t {
    Ok,       // Element gespeichert
    Warning,  // Element gespeichert, Füllstand >= 50 %
    Full      // Element NICHT gespeichert
};
```

- Das Enum ist für alle Buffer gemeint. `[[nodiscard]]` am Enum (C++17) erzwingt, dass jeder `push`-Aufruf ausgewertet wird.
- `Full` heisst ausdrücklich *verworfen*, nicht *jetzt voll*.
- **Warnschwelle fix 50 %:** Die Schwelle wird einmal im Konstruktor berechnet (`m_capacity / 2U`). Danach kostet jeder `push` nur:
  - Füllstand = `(aEnd − aStart) + bEnd`, also zwei Subtraktionen/Additionen
  - einen Vergleich

  Das ist vernachlässigbar.
- **Keine Einschränkung auf Zweierpotenzen:** Ein BIP-Buffer wickelt nie per Modulo um, die Indizes werden nur zurückgesetzt. Zweierpotenzen würden die Implementierung also nicht vereinfachen, und die Halbierung ist ohnehin konstant. Deshalb wird keine unnötige Einschränkung eingeführt.

### 4.5 RawMsg und BipMsgBuffer

**RawMsg** (`gnd/RawMsg.h`, Namespace `gnd`): typunabhängige Sicht auf eine Message. Sie ist das einheitliche Format für alle Wege einer Message: direkt verarbeiten, puffern, von einem Buffer in einen anderen weiterleiten.

```cpp
struct RawMsg final {
    config::ModuleId receiver {};
    TypeId typeId {};
    std::uint16_t size {0U};
    void const* pData {nullptr};      // void: keine Zeigerarithmetik moeglich
};

template <config::ModuleId kReceiver, typename TMsg>
RawMsg makeRawMsg(TMsg const& msg) noexcept;   // alle Pruefungen per static_assert
template <config::ModuleId kReceiver, typename TMsg>
RawMsg makeRawMsg(TMsg const&& msg) = delete;  // keine RawMsg auf Temporaries
```

- **`makeRawMsg()`** prüft beim Kompilieren: trivial kopierbar, standard-layout, registrierte TypeId ungleich 0, Grösse höchstens `kMaxRawMsgSize` (0xFFFF), Receiver nimmt den Typ an (`config::Accepts`, siehe [receiver-check.md](receiver-check.md)). Die Sende-Schnittstelle der Applikation (nicht gnd) ruft es auf und entscheidet, wohin die RawMsg geht.
- **Sicht, keine Kopie:** Eine RawMsg darf nicht länger leben als ihre Quelle (Message auf dem Stack: höchstens bis zum Ende des Aufrufs; im Buffer: bis `release()`). Das gelöschte Overload verhindert `auto r = makeRawMsg<kReceiver>(Msg {...});`.
- **Weitergabe nur per `const&`** (`push()`, `dispatch()`). Erzeugt wird eine RawMsg nur von `makeRawMsg()` und vom Buffer (`peek()`). Keine `const`-Member, damit sie zuweisbar bleibt und `peek(rawMsg)` funktioniert.
- **`void const*`:** Von einer Message (`&msg`) und aus dem Buffer (`std::uint8_t*`) implizit, ohne Cast. Keine leere Basisklasse `Msg`: Für Daten im Buffer wäre ein `reinterpret_cast` nötig (MISRA), die Aggregat-Initialisierung würde zu `Msg {{}, a, b}`, und es bräuchte Alignment auf `max_align_t`.

**BipMsgBuffer** (`gnd::buffer`): ein klassischer Bipartite Buffer mit den Regionen A und B. Schreiben belegt immer zusammenhängenden Speicher, Lesen liefert immer einen zusammenhängenden Block, deshalb gibt es keine Records, die über das Pufferende umbrechen.

```cpp
class BipMsgBuffer final {                  // Copy/Move per = delete gesperrt
public:
    template <std::size_t N>
    explicit BipMsgBuffer(std::array<std::uint8_t, N>& storage) noexcept;   // static_assert: N <= 65536; N = 0 erlaubt (Assert beim ersten push)

    BufferState push(RawMsg const& rawMsg) noexcept;   // kein Template: der Buffer kennt keine Message-Typen
    [[nodiscard]] bool peek(RawMsg& rawMsg) noexcept;  // false = leer; rawMsg.pData zeigt in den Buffer
    void release() noexcept;                            // gibt die gepeekte Message frei
};
```

- **Speicher per `std::array&`:**
  - Die Grösse wird deduziert, man kann sie also nicht falsch angeben.
  - Intern hält die Klasse nur Pointer+Grösse; nur der triviale Konstruktor wird pro `N` instanziert.
  - Lebensdauer: Der Speicher muss den Buffer überleben. Typisch liegen beide statisch nebeneinander.
- **Kein Template im Buffer:** Alle Typprüfungen liegen in `makeRawMsg()`. Die Grösse kann 0xFFFF nicht überschreiten (`size` ist `std::uint16_t`); ob die Message Platz hätte, prüft `push()` per Assert.
- **Indizes:** Intern als `std::size_t`, nur im Record-Header als `std::uint16_t`. Grund: Arithmetik auf `std::uint16_t` wird zu `int` promoviert, und MISRA 7.0.x würde dann an jeder Stelle einen expliziten Cast verlangen. Die Obergrenze von 64 KiB wird per `static_assert` im Konstruktor erzwungen.
- **Interner Record-Header** (nicht öffentlich): `{ ModuleId (u16), TypeId (u16), size (u16) }`, also 6 Byte. Records werden auf `alignof(RecordHeader)` aufgefüllt (2 Byte). Es gibt keine öffentlichen Layout-Konstanten; die Implementierung verwendet `sizeof`/`alignof` des echten Headers. Eine Message, die selbst im leeren Speicher keinen Platz hätte, führt zum Assert `GndAssertId::BufferMessageTooLarge` (Konfigurationsfehler, nicht `Full`).
- **Nebenläufigkeit: mehrere Producer, ein Consumer**
  - `push` läuft **komplett unter `gnd::CriticalSection`**: Platz finden, Header und Payload kopieren, Index aktualisieren. Damit dürfen beliebig viele Producer (Main + mehrere ISRs) in denselben Buffer schreiben.
  - Die Sperrdauer ist proportional zur Message-Grösse. Bei typischen 8–64 Byte liegt sie auf einem Cortex-M4 bei grob ≤ 1 µs. Die Doku nennt eine Richtgrösse für die maximale Message-Grösse.
  - `peek` liest die Indizes unter der Sperre; der Consumer liest den Payload ausserhalb. `release` setzt den Index unter der Sperre. Pro Buffer gibt es **genau einen Consumer**.
  - **`gnd::CriticalSection`:** RAII-Klasse ohne Member, im Framework deklariert. Konstruktor und Destruktor definiert die Applikation in einer eigenen `.cpp` (Link-Zeit-Polymorphie). Anforderungen: verschachtelbar (Zustand statisch in der Implementierung, z.B. Zähler + gesicherte PRIMASK), wirkt als Compiler-/Memory-Barrier. Im Test zählt `tests/support/CriticalSectionMock.cpp` Lock und Unlock.
- **Hinweis zur BIP-Fragmentierung:** `Full` kann auch zurückkommen, wenn die Summe des freien Speichers reichen würde, aber kein zusammenhängender Block frei ist. Faustregel: grösste Message ≪ Kapazität. Das gehört in die Doku.
- **Tests:**
  - leer/voll
  - Übergang `Ok` → `Warning` → `Full`
  - Wrap auf Region B
  - Fragmentierungsfall
  - exakter Füllstand
  - `release` ohne `peek` → Assert
  - FIFO-Reihenfolge
  - Lock-Paare pro Operation
  - Randfälle der Kapazität
  - RawMsg: `makeRawMsg()` beschreibt die Message ohne Kopie; Temporaries werden beim Kompilieren abgewiesen
  - eine RawMsg ohne Buffer direkt verarbeiten und von einem Buffer in einen zweiten weiterleiten (`DispatchTest`)
  - Kapazität, die keine Zweierpotenz ist

### 4.5b BipSignalBuffer (`gnd::buffer`)

Gegenstück zum `BipMsgBuffer` für Signale ohne Payload: Jedes Element besteht nur aus `{ config::ModuleId receiver, config::SignalId signal }`.

```cpp
struct SignalElement final {
    config::ModuleId receiver {};
    config::SignalId signal {};
};

class BipSignalBuffer final {               // Copy/Move per = delete gesperrt
public:
    template <std::size_t N>
    explicit BipSignalBuffer(std::array<SignalElement, N>& storage) noexcept;   // static_assert: N > 0

    BufferState push(config::ModuleId receiver, config::SignalId signal) noexcept;
    [[nodiscard]] bool pop(SignalElement& element) noexcept;    // false = leer
    [[nodiscard]] std::size_t count() const noexcept;
    [[nodiscard]] std::size_t capacity() const noexcept;
};
```

- **Wie beim Message-Buffer:** `BufferState` mit `Warning` ab 50 % (Anzahl Elemente); alle Operationen unter `CriticalSection`; mehrere Producer, ein Consumer.
- **`pop()` statt `peek()`/`release()`:** Das Element wird kopiert, es zeigt nichts in den Buffer. Ein separates Freigeben ist deshalb nicht nötig. Ein gemeinsames Interface mit dem POD-Buffer ist nicht vorgesehen.
- **Intern ein Ringpuffer:** Alle Elemente sind gleich gross, es gibt also keine Fragmentierung, und die BIP-Logik mit zwei Regionen wäre überflüssig. Der Name ist der Symmetrie wegen geblieben. Die Indizes laufen ohne Modulo um, mit Vergleich und Subtraktion.
- **Typisierter Speicher** (`std::array<SignalElement, N>&`) statt Bytes: kein `memcpy`, keine Deviation. `pop()` liefert eine Kopie des Elements (4 Byte).
- **N = 0** wird zur Compile-Zeit abgewiesen; ein Signal-Buffer ohne Platz ist immer ein Fehler.
- **Tests:**
  - leer
  - Roundtrip
  - FIFO
  - Warnung ab halber Kapazität
  - voll
  - Umlauf des Index
  - Kapazität 1
  - `pop` auf leerem Buffer lässt das Element unverändert
  - Lock-Paare
  - 10 000 pseudo-zufällige Operationen gegen eine Referenz-Queue

### 4.6 Dispatch-Helper

```cpp
template <typename TMsg, typename THandler>
void dispatch(RawMsg const& rawMsg, THandler& handler) noexcept {
    bool const matches {(rawMsg.typeId == TypeIdOf<TMsg>::kValue) && (rawMsg.size == sizeof(TMsg))};
    gnd_dispatcher_assert(matches, rawMsg.receiver, rawMsg.typeId);
    TMsg msg {};
    internal::CopyBytes::copyBytes(&msg, rawMsg.pData, sizeof(TMsg));       // memcpy auf Stack-Instanz, keine Casts (DEV-001)
    handler.handleMsg(msg);                       // Konvention: handleMsg(TMsg const&)
}
```

- Der `switch` über die TypeId liegt bei der Applikation:

  ```cpp
  RawMsg e {};
  if (buffer.peek(e)) {
      switch (e.typeId) {
          case TypeIdOf<MessageA>::kValue: dispatch<MessageA>(e, receiver); break;
          case TypeIdOf<MessageB>::kValue: dispatch<MessageB>(e, receiver); break;
          default: /* Applikationsentscheid */ break;
      }
      buffer.release();
  }
  ```

- **Timeouts:** `dispatch(timer::TimeoutElement const&, THandler&)` ruft per Konvention `handler.handleTimeout(element.timerId)` auf. Den Empfänger wählt die Applikation per `switch (element.receiver)`.
- **Bewusst trivial:** Es gibt keine Detection-Prüfung und keinen Marker-Helper. Fehlt ein passendes `handleMsg`, meldet der Compiler einen Fehler.
- **Konvention `handleMsg(TMsg const&)`:** keine Kopie und keine In/Out-Parameter-Problematik. Übergabe als Wert kompiliert ebenfalls, das Framework schreibt nichts vor.
- **Bekannte Grenze:** Compiler warnen in der Regel nicht vor Slicing oder impliziten Konvertierungen. Erbt ein Message-POD von einem anderen, kann `handleMsg(Basis const&)` stillschweigend gewählt werden. Message-PODs erben deshalb nicht voneinander.

### 4.6b Timer (`gnd::timer`)

Unterordner `extern/gnd/src/gnd/timer/` mit eigenem Namespace, gebaut in derselben Library. Wer keine Timer verwendet, bezahlt nichts, weil der Linker `TimeoutManager.cpp` dann nicht übernimmt.

```cpp
namespace gnd::timer {
    using Tick = std::uint32_t;      // 1 Tick = 1 ms, modulo 2^32
    enum class TimerId : std::uint16_t {};   // opakes Enum; nur zusammen mit der ModuleId eindeutig
    Tick getTick() noexcept;         // Link-Zeit-Hook der Applikation

    class TimerBase {                            // Listenelement; Speicher im Modul; Copy/Move per = delete gesperrt
    public:
        TimerId timerId() const noexcept;
        bool isRunning() const noexcept;
    protected:
        explicit TimerBase(TimerId id) noexcept;
        ~TimerBase() = default;
    private:
        friend class TimeoutManager;
        // m_timerId, m_receiver, m_expiry (absolute Soll-Zeit), m_pNext, m_running
    };

    template <std::uint16_t TId>   // Timer<1U>; kId ist vom Typ TimerId
    class Timer final : public TimerBase {
    public:
        static constexpr TimerId kId {TId};       // fuer case-Labels
    };

    struct TimeoutElement final { config::ModuleId receiver; TimerId timerId; };   // eigener Header TimeoutElement.h

    class TimeoutManager final {                 // Copy/Move per = delete gesperrt
    public:
        void start(config::ModuleId receiver, TimerBase& timer, Tick duration) noexcept;  // laufend -> Neustart
        void stop(TimerBase& timer) noexcept;
        bool nextTimeout(Tick now, TimeoutElement& element) noexcept;   // now: einmal gelesener getTick()-Wert
    private:
        TimerBase* m_pHead;                       // einzige Daten: Wurzel der Liste
    };
}
```

- **Keine Obergrenze für die Anzahl Timer:** Der Manager speichert nur die Wurzel der Liste aktiver Timer. `TimerBase` ist das Listenelement, der Speicher liegt im Modul. Ein laufender Timer darf deshalb nicht zerstört werden.
- **Timer-IDs pro Modul:** Im Modul-Header werden alle Timer mit `using` an einem Ort deklariert (`using KeepAliveTimer = Timer<1U>;`). Die ID ist nur zusammen mit der `ModuleId` eindeutig. Doppelte IDs innerhalb eines Moduls findet nur das Review. `TimerId` ist wie `TypeId` ein opakes Enum; der Template-Parameter bleibt eine Zahl, damit `Timer<1U>` lesbar bleibt. Die Id 0 ist reserviert (`TimerId {}` = kein Timer); `Timer<0U>` wird per `static_assert` abgewiesen.
- **Modul-Basisklasse in der Applikation:** Sie versteckt die Manager-Referenz und setzt die eigene `ModuleId` ein, sodass ein Modul keine Timeouts mit falscher ID starten kann. Vorlage: `projects/pc_basic/ModuleBase.h`.
- **Sortiert nach absoluter Soll-Zeit:**
  - `start()` kostet O(n), `nextTimeout()` O(1).
  - Bei gleicher Ablaufzeit gilt die Startreihenfolge.
  - Ein `start()` auf einen laufenden Timer startet ihn neu.
  - `stop()` auf einen nicht laufenden Timer hat keine Wirkung.
- **Soll-Zeit statt Startzeit und Dauer:** `start()` berechnet `m_expiry = getTick() + duration` (modulo 2^32). Sortieren und Ablaufprüfung vergleichen nur noch Soll-Zeiten, überlaufsicher und ohne Casts: „a liegt nicht nach b“ heisst `(b - a) <= kMaxDuration`. Ein Timer, dessen Soll-Zeit bereits vorbei ist, wird ganz normal einsortiert und läuft beim nächsten `nextTimeout()` ab. Das ist auch die Grundlage für spätere Timer ohne Schlupf (Soll-Zeit = alte Soll-Zeit + Periode).
- **`nextTimeout(now, …)` mit einmal gelesenem Tick:** Die Runtime liest `getTick()` einmal, holt mit diesem Wert in einer Schleife alle abgelaufenen Timer ab und prüft danach z.B. die Message-Queues.
  - Ein Timer, den ein Handler in dieser Schleife startet, hat eine Soll-Zeit nach `now` und gilt als nicht abgelaufen. Er kann also nicht vorzeitig ausgeliefert werden, und ein Neustart mit Dauer 0 führt nicht zu einer Endlosschleife. Er kommt im nächsten Durchlauf.
  - Abgelaufen heisst: Soll-Zeit liegt nicht nach `now`, also `(now - expiry) <= kMaxDuration` (modulo 2^32).
  - Daraus folgt: Alle verglichenen Zeitpunkte dürfen höchstens `kMaxDuration = 2^31 - 1` Ticks (ca. 24,8 Tage) auseinanderliegen. Eine längere Dauer führt zu `GndAssertId::TimerDurationTooLong`; abgelaufene Timer müssen innerhalb dieser Spanne abgeholt werden.
- **Ein `TimeoutManager` pro Prioritätskontext, ohne Sperre.** Er wird nur aus seinem eigenen Kontext bedient. Ein Timer, der zu einem anderen Manager gehört, führt bei `start()`/`stop()` zu `GndAssertId::TimerNotOwned`.
- **Kein Scheduler:** Die Schleife mit `nextTimeout()` und die Auswahl des Empfängers per `switch (element.receiver)` liegen in der projektspezifischen Runtime. `gnd::dispatch(timeoutElement, handler)` (in `Dispatch.h`) ruft per Konvention `handler.handleTimeout(timerId)` auf.
- **Bewusst noch nicht enthalten:** periodische Timer und Timer ohne Schlupf. Beides lässt sich im bestehenden Design nachrüsten, etwa mit einem Neustart ab der letzten Ablaufzeit statt ab jetzt.
- **Tests:**
  - Ablauf exakt nach der Dauer
  - Dauer 0
  - Reihenfolge nach Ablaufzeit bzw. nach Start
  - Neustart, Stop (am Anfang, in der Mitte, nicht laufend)
  - Überlauf des Ticks
  - Start im Handler läuft nicht zu früh ab; Neustart mit Dauer 0 im Handler kommt erst im nächsten Durchlauf
  - `kMaxDuration` läuft genau ab; grössere Dauer → Assert
  - 20 000 pseudo-zufällige Operationen gegen ein Referenzmodell mit 64-Bit-Zeit über den Überlauf hinweg
  - Timer eines fremden Managers → Assert

### 4.7 Exemplarische Deviation (DEV-001 CopyBytes)

`docs/misra-deviations.md` wird als Vorlage nach *MISRA Compliance:2020* aufgebaut. Jeder Record enthält:

| Feld | Inhalt bei DEV-001 |
|---|---|
| ID / Regel | DEV-001 / die konkrete Regel, die Axivion für `std::memcpy` meldet (Regel-ID aus dem ersten Axivion-Lauf übernehmen) |
| Geltungsbereich | ausschliesslich `extern/gnd/src/gnd/internal/CopyBytes.h`; Zugriff nur für die per `friend` eingetragenen Nutzer (`BipMsgBuffer`, `dispatch`), vom Compiler erzwungen |
| Begründung | Ein typsicheres Kopieren der Objektrepräsentation ist ohne `memcpy` nur mit `reinterpret_cast` möglich, und das ist schlechter. `std::bit_cast` gibt es erst ab C++20. |
| Risiken | Grössen-Mismatch, Überlappung, Nicht-POD-Typ |
| Massnahmen | `static_assert` auf trivially copyable / standard layout; Grösse immer `sizeof(T)`; Laufzeit-Assert auf `element.size`; Quelle und Ziel überlappen nie (Stack ↔ Buffer) |
| Nachweis | Unit-Tests in `DispatchTest`/`BipMsgBufferTest` |
| Genehmigung | Name, Datum (Platzhalter für den Genehmigungsprozess) |

Im Code verweist ein Kommentar an der Stelle auf `DEV-001`, plus die passende Axivion-Suppression-Syntax.

**Pattern „statische Klasse + friend“:** `CopyBytes` ist das erste Beispiel für ein Muster, das auch für den produktspezifischen Abstraction-Layer vorgesehen ist. Eine Klasse hat nur private statische Methoden; wer sie aufrufen darf, steht als `friend` in der Klasse und wird vom Compiler durchgesetzt. Das braucht unter MISRA C++:2023 keine Deviation; das `friend`-Verbot war die AUTOSAR-Regel A11-3-1 (gegen die Axivion-Konfiguration verifizieren). In Kauf genommen wird:
- Die Klasse kennt ihre Nutzer.
- Die Freigabe gilt pro Klasse, nicht pro Methode.
- Template-Friends brauchen Vorwärtsdeklarationen.

---

## 5. Umsetzungsphasen

Jede Phase endet mit grünen Tests, warnungsfreiem Build (`-Werror`; bis 2026-11 MSVC `/W4 /WX`) und sauberem clang-tidy-Lauf.

| # | Phase | Inhalt | Abnahme |
|---|---|---|---|
| 0 | **Fundament** | CMake + Presets (MSVC/Ninja), GoogleTest, `.clang-format`/`.clang-tidy`/`.editorconfig`/`.gitattributes`, Verzeichnis-Umbau nach `lib/gnd`, `src/config` → `projects/pc_basic/config`, Test-Config, **Compile-Fehler aus 2.1 beheben**. Zusätzliches Target `gnd_compile_check` kompiliert die Library mit abgeschalteten Exceptions/RTTI (`/EHs-c- /GR- -D_HAS_EXCEPTIONS=0`). | Leerer Test und ein Dummy-Death-Test laufen; alle Header kompilieren einzeln (Self-Contained-Check) |
| 1 | **Asserts** | `AssertHandler`, `GndAsserts.h`, Gnd-Scopes in Test- und Example-Config, Test-Hook | Death-Tests für beide Packing-Varianten |
| 2 | **Status** | wie 4.2 | Tests inkl. Kaskade, erster Fehler bleibt erhalten, Destruktor-Assert und Type-Traits |
| 3 | **TypeId** | wie 4.3 | Tests |
| 4 | **BufferState + BipMsgBuffer** | wie 4.4/4.5, `CopyBytes`, `CriticalSection` | Testkatalog aus 4.5 |
| 5 | **Dispatch** | wie 4.6 | Tests: korrekter Aufruf, Typ- und Size-Mismatch → Assert |
| 6 | **Example `pc_basic`** | Producer/Consumer über einen `BipMsgBuffer` mit 2–3 Message-Typen und Status-Kaskade | Läuft auf der Konsole; dient als Referenz für den Config-Contract |
| 7 | **Doku** | `config-contract.md`, `misra-deviations.md` (DEV-001), Kurz-README | Review |
| – | *später* | ~~Enum-Buffer~~ (`SignalBuffer`), ~~Nucleo-Example~~ (example1), ~~Konzept zur prioritätsbasierten IRQ-Maskierung (BASEPRI-Schwelle)~~ (`psal::HighPrioLock` in example1, siehe `EXAMPLE1.md` 4.5), Axivion-Integration in CI, ggf. Prüfregel „`Status&`-Funktion ohne Guard“ | – |

### 5.1 Stand der Umsetzung (2026-10-03)

Die Phasen 0–7 sind umgesetzt, auf dem Branch `feature/initial-implementation`:

- **Tests:** 74 Tests, davon 16 Death-Tests, grün in MSVC Debug und Release. Eine Gegenprobe mit falschem Assert-Muster liess alle damaligen Death-Tests scheitern, die Muster greifen also.
- **Warnungen:** keine unter MSVC `/W4 /WX /permissive-`; clang-tidy ohne Befund.
- **Cross-Compile:** `arm-none-eabi-g++` 13.3 (Cortex-M4, `-Wconversion -Wsign-conversion -Wshadow -Werror …`) kompiliert Library, Example und jeden Header einzeln warnungsfrei. `BipMsgBuffer.o` belegt mit `-Os` 338 Byte Flash (inkl. Assert für zu grosse Messages).

Abweichungen vom Entwurf oben:

- Das Element heisst `RawMsg` und liegt mit `makeRawMsg()` direkt in gnd. Dispatch und Applikation hängen dadurch nur von `RawMsg` ab, nicht vom Buffer.
- `peek()` ist nicht `const`, weil es sich das gepeekte Element für `release()` merkt.
- `Status` ist header-only (keine `.cpp`).
- Der Record-Header ist ein Implementierungsdetail in `BipMsgBuffer.cpp`.
- `CriticalSection` liegt nicht in der Config, sondern im Framework (`gnd/CriticalSection.h`, ohne Member). Konstruktor und Destruktor liefert die Applikation per Link-Zeit-Polymorphie (Example: `CriticalSection.cpp`, Tests: `support/CriticalSectionMock.cpp`).
- Der Test-Hook beendet mit `std::_Exit` statt `std::abort`, damit der Debug-CRT von MSVC keinen Dialog öffnet.
- `/EHsc /GR` werden global entfernt und nur für die Tests (GoogleTest) wieder gesetzt. Library-Compile-Check und Example bauen ohne Exceptions/RTTI.

---

## 6. Offene Punkte

Alle bisherigen Fragen (O1–O6) sind entschieden und oben eingearbeitet. Offen sind nur noch Punkte, die der erste Axivion-Lauf klärt:

- Welche Regel-ID meldet Axivion für `memcpy`? Die ID wird in DEV-001 übernommen.
- Ist Early-Return in der Regelkonfiguration erlaubt (kein Single-Exit-Zwang)?
- Meldet Axivion `friend`-Deklarationen (nur relevant, falls AUTOSAR-Regeln aktiv sind)?
- Meldet Axivion das opake Enum `TypeId` (AUTOSAR A7-2-1, nur Enumerator-Werte; ebenfalls nur relevant, falls AUTOSAR-Regeln aktiv sind)?
