# gnd

Ein schlankes, platform-unabhängiges C++17-Framework für Bare-Metal-Firmware, ausgerichtet auf MISRA C++:2023. Es braucht keine GUI-Tools und keine Code-Generierung; der optionale Python-Generator kojin (`extern/kojin/`) erzeugt auf Wunsch die TypeId-Registrierung und die Verteilung der Messages an die Module.

| Baustein | Header | Zweck |
|---|---|---|
| Asserts | `gnd/GndAsserts.h` | `gnd_assert(condition, GndAssertId)` u.a.; immer aktiv, Hook in der Applikation; jedes Modul hat eigene Asserts mit Präfix und Scope (z.B. `app_assert`) |
| Status | `gnd/Status.h` | Fehlerbehandlung ohne Exceptions (Kaskaden-Pattern mit Prüfpflicht) |
| Typ-IDs | `gnd/TypeId.h` | 16-Bit-IDs für POD-Typen, Eindeutigkeitsprüfung zur Compile-Zeit |
| RawMsg | `gnd/RawMsg.h` | Typunabhängige Sicht auf eine Message; `makeRawMsg()` prüft den Message-Typ beim Kompilieren |
| MessageBuffer | `gnd/buffer/MessageBuffer.h` | Bipartite Buffer für Messages als `RawMsg` (mehrere Producer, ein Consumer) |
| SignalBuffer | `gnd/buffer/SignalBuffer.h` | Buffer für Signale (Empfänger + SignalId) ohne Payload |
| IdleGuard | `gnd/buffer/IdleGuard.h` | Busy-Bit jedes Buffers in einer gemeinsamen Maske; `areAllIdle()` entscheidet vor `__WFI()`, ob geschlafen werden darf |
| Timer | `gnd/timer/TimeoutManager.h`, `Timer.h` | Timeouts ohne Obergrenze für die Anzahl Timer (Timer liegen im Modul), überlaufsicher, ohne Scheduler |
| Dispatch | `gnd/Dispatch.h` | `RawMsg` an `handler.handleMsg(T const&)`, Timeout an `handler.handleTimeout(TimerId)` übergeben |

## Kurzbeispiel

```cpp
static std::array<std::uint8_t, 256U> storage {};
gnd::buffer::MessageBuffer buffer {storage};

// Sende-Schnittstelle der Applikation: RawMsg erzeugen (alle Typpruefungen) und entscheiden, wohin sie geht
template <config::ModuleId kReceiver, typename TMsg>
[[nodiscard]] bool send(TMsg const& msg) {                          // false: buffer full
    return buffer.push(gnd::makeRawMsg<kReceiver>(msg));     // oder direkt: dispatch<TMsg>(rawMsg, handler)
}

// Producer (z.B. ISR)
bool const stored {send<config::ModuleId::Controller>(TemperatureMeasured {2150, 0U})};

// Dimensionierung: höchster Füllstand seit dem letzten Aufruf (> capacity(): Überlauf), danach neue Messung
std::size_t const peak {buffer.takePeak()};

// Consumer
gnd::RawMsg rawMsg {};
while (buffer.peek(rawMsg)) {
    switch (rawMsg.typeId) {
        case gnd::TypeIdOf<TemperatureMeasured>::kValue:
            gnd::dispatch<TemperatureMeasured>(rawMsg, controller);   // ruft controller.handleMsg(msg)
            break;
        default:
            break;
    }
    buffer.release();
}
```

Das vollständige Beispiel steht in [projects/pc_basic](projects/pc_basic).

## Devcontainer

Die Toolchain läuft in einem Container (WSL 2 + Docker Engine): Ubuntu 26.04 LTS mit der STM32CubeCLT 1.23.0 (Firmware), Clang 22 (alles, was auf dem PC läuft) und Python mit den Paketen der Tools. Auf Windows braucht es nur VS Code, WSL, Docker und für das Board usbipd-win; Compiler, CMake oder Python werden dort nicht gebraucht. Beschrieben in [.devcontainer/Dockerfile](.devcontainer/Dockerfile).

Einmalig:

1. WSL-Instanz mit Docker Engine, z.B. `wsl --install -d Debian --name Devcontainers`, darin Docker Engine nach [docs.docker.com/engine/install/debian](https://docs.docker.com/engine/install/debian/) und `sudo usermod -aG docker $USER`.
2. Repository **im Linux-Dateisystem** der Instanz klonen (z.B. `~/git/gnd`), nicht unter `/mnt/c`: Zugriffe über die Grenze Windows/Linux sind langsam.
3. Installer der STM32CubeCLT holen (ST-Konto nötig): *STM32CubeCLT-DEB* 1.23.0 von [st.com](https://www.st.com/en/development-tools/stm32cubeclt.html), die heruntergeladene Datei `stm32cubeclt_1.23.0-Lin-Deb-x86_64.sh.zip` unverändert nach `.devcontainer/downloads/` legen (nicht eingecheckt; das Dockerfile prüft die SHA-256). Das Image enthält damit die STM32CubeCLT und wird nur lokal gebaut, nicht veröffentlicht (ST-Lizenz SLA0048).
4. VS Code: Erweiterungen *Remote Development* (WSL, Dev Containers) und *Container Tools*.

Arbeiten: VS Code mit der WSL-Instanz verbinden (*WSL: Connect to WSL using Distro*), *File > Open Workspace from File* > `gnd.code-workspace` im Klon, dann *Dev Containers: Reopen in Container* (der erste Build dauert einige Minuten).

Nach jedem Neubau des Containers (*Dev Containers: Rebuild Container*, nötig nach Änderungen in `.devcontainer/`) installiert VS Code die Erweiterungen neu. Zeigt eine davon in der Erweiterungsansicht *Restart Required* (z.B. Debug Tracker, eine Abhängigkeit von Cortex-Debug), diesen Knopf drücken; sonst startet Cortex-Debug nicht ("GDB executable \"undefined-gdb\" was not found").

### Nucleo-Board im Devcontainer

Das Board (ST-LINK und serielle Konsole) kommt mit [usbipd-win](https://github.com/dorssel/usbipd-win) von Windows nach WSL; der Container sieht es dann ohne Neustart.

Einmalig:

1. usbipd-win installieren (PowerShell als Administrator): `winget install --exact dorssel.usbipd-win`
2. ST-LINK V3 zur Weitergabe freigeben (PowerShell als Administrator, Board angeschlossen): `usbipd bind --hardware-id 0483:3754`
3. udev-Regel in der WSL-Instanz, damit der Benutzer des Containers den ST-LINK ohne root öffnen darf (in WSL, im Klon):

   ```
   sudo cp .devcontainer/wsl/49-stlink.rules /etc/udev/rules.d/
   sudo udevadm control --reload-rules && sudo udevadm trigger
   ```

Nach jedem Einstecken (PowerShell, ohne Administrator): `usbipd attach --wsl --hardware-id 0483:3754`. Solange das Board an WSL hängt, sieht Windows es nicht (auch nicht COM5). Zurück an Windows: `usbipd detach --hardware-id 0483:3754` oder Board ausstecken.

Dann im Container: Debuggen mit *H533: active CMake project*, serielle Konsole mit dem Task *serial: Nucleo console* (115200 Baud, beenden mit Ctrl+A, Ctrl+X).

## Build (PC)

Die PC-Projekte (`gnd_tests`, `minerva_tests`, `pc_basic`, `exampleN_sim`, `exampleN_tests`) haben die Presets aus [cmake/presets/host.json](cmake/presets/host.json); Compiler ist Clang 22 des Devcontainers ([cmake/host-toolchain.cmake](cmake/host-toolchain.cmake), Version geprüft). Debuggen mit *PC: active CMake project* (gdb, im integrierten Terminal; die Simulationen erhalten dort auch F1 .. F4).

```
cd projects/gnd_tests
cmake --preset Debug
cmake --build --preset Debug
ctest --preset Debug
```

Weitere Presets:

- `Sanitize`: AddressSanitizer und UndefinedBehaviorSanitizer; der erste Befund beendet das Programm.
- `Coverage`: Source-based Coverage von Clang ([cmake/Coverage.cmake](cmake/Coverage.cmake)). In VS Code: Testing > *Run Tests with Coverage*; die Abdeckung erscheint im Editor und in der Ansicht *Test Coverage*. Auf der Kommandozeile:

  ```
  cmake --build --preset Coverage --target coverage_clean
  ctest --preset Coverage
  cmake --build --preset Coverage --target coverage
  ```

  Ergebnis in `build/Coverage/coverage/`: `lcov.info`, `html/index.html` und eine Übersicht auf der Konsole.

Projekte:

- `gnd_tests`: Unit-Tests (GoogleTest). Asserts werden mit Death-Tests geprüft.
- `minerva_tests`: Unit-Tests der plattformunabhängigen Teile von minerva
- `pc_basic`: Example
- `example1_sim`, `example2_sim`: realistische Beispiele als Konsolen-Simulation, `example1_tests`, `example2_tests`: deren Unit-Tests

## Build (Nucleo-H533RE)

Das realistische Beispiel [projects/example1](projects/example1) läuft auch auf dem Nucleo-H533RE (LED, Taster, serielle Konsole über USB). Benötigt wird die STM32CubeCLT 1.23.0 (im Devcontainer installiert, Umgebungsvariable `STM32CLT_PATH`); sie liefert Compiler, CMake, Ninja, ST-LINK_gdbserver und SVD-Datei. In VS Code: CMake Tools, Cortex-Debug und clangd (installiert der Devcontainer), keine ST-Extension. Flashen und Debuggen: [Nucleo-Board im Devcontainer](#nucleo-board-im-devcontainer). Das CMake-Projekt der Firmware liegt in [projects/example1/example1_h533](projects/example1/example1_h533):

```
cd projects/example1/example1_h533
cmake --preset Debug               # bzw. Release
cmake --build --preset Debug
```

Ergebnis: `example1_h533.elf` und `.hex`. Bausteine: Treiber in [extern/minerva-h533/targets/h533/minerva/drv](extern/minerva-h533/targets/h533/minerva/drv), Dispatcher in [extern/minerva/src/minerva](extern/minerva/src/minerva), ST-Header in [extern/minerva-h533/third_party/st](extern/minerva-h533/third_party/st). Details in [docs/EXAMPLE1.md](docs/EXAMPLE1.md).

## Statische Analyse

- **Axivion** ist die Referenz für MISRA C++:2023.
- Lokal: die Warnungen aus [cmake/Warnings.cmake](cmake/Warnings.cmake) (`-Werror`, GCC und Clang), `clang-tidy` (Konfiguration in [.clang-tidy](.clang-tidy)), `clang-format` ([.clang-format](.clang-format)).

  ```
  clang-tidy -p build/Debug --extra-arg=-Wno-unused-command-line-argument <dateien>
  ```

## Doku

- [docs/PLAN.md](docs/PLAN.md): Design und Entscheidungen
- [docs/config-contract.md](docs/config-contract.md): was die Applikation bereitstellen muss
- [docs/EXAMPLE1.md](docs/EXAMPLE1.md): realistisches Beispiel (PC und Nucleo-H533RE)
- [docs/misra-deviations.md](docs/misra-deviations.md): dokumentierte Abweichungen (DEV-001, DEV-002)
