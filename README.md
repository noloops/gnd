# gnd

Eine schlanke, plattformunabhängige C++17-Bibliothek mit Bausteinen für Bare-Metal-Firmware, ausgerichtet auf MISRA C++:2023.

| Baustein | Header | Zweck |
|---|---|---|
| Asserts | `gnd/GndAsserts.h` | `gnd_assert(condition, GndAssertId)` u.a.; immer aktiv, Hook in der Applikation; jedes Modul hat eigene Asserts mit Präfix und Scope (z.B. `app_assert`) |
| Status | `gnd/Status.h` | Fehlerbehandlung ohne Exceptions (Kaskaden-Pattern mit Prüfpflicht) |
| CriticalSection | `gnd/CriticalSection.h` | Verschachtelbare RAII-Sperre; Konstruktor und Destruktor definiert die Applikation |
| Version | `gnd/Version.h` | Versionsnummer `kVersion`, vom direkten Nutzer mit `static_assert` auf Gleichheit geprüft |
| Typ-IDs | `gnd/TypeId.h` | 16-Bit-IDs für POD-Typen; jeder Typ hat zur Compile-Zeit genau eine ID, kojin vergibt sie eindeutig |
| RawMsg | `gnd/RawMsg.h` | Typunabhängige Sicht auf eine Message; `makeRawMsg()` prüft den Message-Typ beim Kompilieren |
| MessageBuffer | `gnd/buffer/MessageBuffer.h` | Bipartite Buffer für Messages als `RawMsg` (mehrere Producer, ein Consumer) |
| SignalBuffer | `gnd/buffer/SignalBuffer.h` | Buffer für Signale (Empfänger + SignalId) ohne Payload |
| IdleGuard | `gnd/buffer/IdleGuard.h`, `gnd/buffer/IdleManager.h` | Busy-Bit jedes Buffers in einer gemeinsamen Maske; `areAllIdle()` entscheidet vor `__WFI()`, ob geschlafen werden darf |
| Timer | `gnd/timer/TimeoutManager.h`, `gnd/timer/Timer.h`, `gnd/timer/Tick.h` | Timeouts ohne Obergrenze für die Anzahl Timer (Timer liegen im Modul), überlaufsicher, ohne Scheduler; Zeitbasis `getTick()` (1 ms) definiert die Applikation |
| Dispatch | `gnd/Dispatch.h` | `RawMsg` an `handler.handleMsg(T const&)`, Timeout an `handler.handleTimeout(TimerId)`, Signal an `handler.handleSignal(SignalId)` übergeben |

# Einführung

`extern/gnd`, `extern/minerva` und `extern/kojin` sind Bausteine für Bare-Metal-Firmware mit wenig Overhead, welche leicht verständlich ist, sich gut debuggen und statisch analysieren lässt. Unterstützt wird bewusst nur ein einfaches Scheduling mit einer oder – unter Einsatz von PendSV, jedoch ohne SVC – mit zwei Prioritäten. Mit `kojin` ergänzt ein schlanker Code-Generator die beiden Bibliotheken `gnd` und `minerva`, wobei als Input lediglich einfache Textdateien mit Modul-Definitionen dienen. Unter anderem dadurch lässt sich der Code gut mit KI-Unterstützung entwickeln. Die Implementierung erfolgt in C++17 mit dem Ziel vollständiger Konformität zu MISRA C++:2023.

Das Repository gnd wird später nur noch Beispiele enthalten, die demonstrieren, wie die Bausteine zusammenspielen. Die beiden Beispiele example1 und example2 setzen als Hardware auf ein NUCLEO-H533RE, wobei das zweite zusätzlich das Sensor-Shield X-NUCLEO-IKS4A1 nutzt. Beide lassen sich ebenso als Simulation auf dem PC ausführen. Funktionalität, die in Produkten eingesetzt wird, gehört grundsätzlich in eigene Git-Submodule. Vorläufig liegen `gnd`, `minerva`, `minerva-h533` und `kojin` jedoch als gewöhnliche Ordner unter `extern/`, damit sie sich leichter überarbeiten lassen, ohne bei jeder Änderung mehrere Repositories anpassen zu müssen.
## gnd
Das künftige Git-Submodul `gnd` bildet das Fundament. Es stellt plattformunabhängige Basismodule für Messages, Buffer, Timer und Dispatch bereit, ergänzt um Asserts und eine Fehlerbehandlung ohne Exceptions. Mit diesen Elementen lassen sich unterschiedliche Bare-Metal-Architekturen umsetzen – und genau darin liegt der Unterschied zu einem Framework: Ein Framework gibt die Struktur vor, übernimmt die Kontrolle über den Programmablauf und ruft den Applikationscode an festgelegten Stellen auf. Produkte stellen jedoch sehr unterschiedliche Anforderungen an Reaktionszeit, Prioritäten und Energieverbrauch, sodass eine für ein Produkt ideale Lösung für ein anderes ungeeignet sein kann. `gnd` gibt deshalb weder einen Scheduler noch eine feste Message-Architektur vor. Stattdessen wurden seine Komponenten so entworfen, dass sich auch grundverschiedene Systemdesigns mit geringem Aufwand daraus zusammensetzen lassen.

Der Umfang von `gnd` ist bewusst klein gehalten; die Bibliothek besteht aus knapp zwanzig Units. Eine solche Codebasis mit klar umrissenem Inhalt ändert sich selten, sodass einzelne Releases lange gültig bleiben. Deshalb genügt es, dass `gnd` eine einzige Versionsnummer trägt und jeder Nutzer exakt diese Version verlangt. Ein `static_assert` vergleicht beim Kompilieren die erwartete mit der vorhandenen Nummer und bricht den Build bei einer Abweichung ab. Komplexe Regeln zur Kompatibilität zwischen verschiedenen Ständen sind somit überflüssig. Wechselt ein Produkt auf eine neue Version, müssen unter Umständen auch andere Submodule nachgezogen werden – bei einer stabilen Bibliothek kommt dies aber nur selten vor. Eine solche statische Versionis-Kontrolle wird auch für `minerva` und dem von `kojin` generierten Code eingesetzt.

Eine Hauptaufgabe von `gnd` besteht darin, die Grundfunktionalität für das Messaging – inklusive Buffering und Dispatching – bereitzustellen. Eine Message ist dabei eine `struct`-Instanz, die asynchron an ein Modul gesendet wird. Die Referenzierung der Module erfolgt über ein Enum, das die Applikation in einem Konfigurations-Header definiert. Ein weiterer Konfigurations-Header stellt ein template-basiertes Typsystem bereit, mit dem sich zur Kompilierzeit und ohne RTTI für jedes Message-`struct` eine eindeutige Typ-ID ermitteln lässt. Für reine Ereignisse ohne Nutzdaten gibt es zusätzlich Signale, die lediglich aus dem Empfänger sowie einem Wert aus einem weiteren konfigurierbaren Enum bestehen.

Dass eine Bibliothek Konfigurations-Header der Applikation einbindet, ist bei Bare-Metal-Firmware der Normalfall: Das System wird als Ganzes gebaut, sodass alle Module und Messages bereits beim Kompilieren feststehen. `gnd` setzt globale Konfigurations-Header konsequent ein und nutzt damit einen zentralen Vorteil eingebetteter Systeme – den statisch und vollständig bekannten Ausführungskontext.
## minerva
Das künftige Git-Submodul `minerva-h533` enthält die Treiber für den STM32H533, etwa für Interrupt-Eingänge, I2C, UART und den System-Tick. Sie greifen über einen aus der SVD-Datei generierten Register Access Layer direkt auf die Peripherie zu und verzichten vollständig auf HAL und LL von ST. Im Produkt werden diese Treiber hinter einem minimalistischen, produktspezifischen Abstraction-Layer verborgen, sodass die Applikation sie nie direkt verwendet. Daraus ergibt sich eine Freiheit, die vielen Treiber-Bibliotheken fehlt: Die Treiber-Klassen müssen kein plattformübergreifendes Interface anbieten. Ein solches Interface zwingt zum kleinsten gemeinsamen Nenner aller Mikrocontroller und verdeckt gerade jene Fähigkeiten, die eine Peripherie besonders macht. Ohne diese Vorgabe darf sich ein Treiber gezielt nach der Hardware richten und auch Spezialfälle abdecken – etwa eine Drehzahlmessung, die einen bestimmten Timer-Typ voraussetzt. Die Anpassung an die Anforderungen des Produkts übernimmt der darüberliegende Abstraction-Layer: Da er produktspezifisch ist, bleibt er schlank; statische Konfiguration kann so konsequent aus dessen Interface ausgeschlossen werden.

Für Upcalls – also Meldungen eines Treibers an die Applikation – wird das reguläre Messaging eingesetzt. Ein Treiber sendet direkt aus seiner Interrupt-Routine eine Message, etwa wenn ein Eingang seinen Zustand ändert oder die UART ein Byte empfängt; die Applikation verarbeitet diese später asynchron wie jede andere Message oder jedes Signal. Ein separater Callback-Mechanismus ist dadurch überflüssig: Es lassen sich dasselbe Routing und Buffering wie für alle anderen Messages nutzen.

`minerva` stellt die Message-Typen sowie die statische Dispatch-Funktionalität für diese Upcalls bereit – konkret ein statisches Methoden-Template für Messages und eine statische Methode für Signale. Als reine Schnittstellen-Definition ist `minerva` plattformunabhängig und wird künftig in einem eigenen Git-Submodul versioniert. Wichtig dabei ist, dass `minerva` keine festen Upcall-Interfaces vorschreibt, sondern lediglich die Message-Typen definiert, die eine Treiber-Bibliothek nutzen kann. Dieser Umstand muss bei der Portierung auf eine andere Treiber-Bibliothek berücksichtigt werden.

In den Beispielen nutzt nicht nur die Treiberschicht, sondern die gesamte Applikation die Dispatch-Funktionalität von `minerva`. Dieser Ansatz ist einfach und pragmatisch, da ein Routing der eingehenden Messages ohnehin erforderlich ist. Gibt es zudem nur eine einzige zentrale Dispatch-Methode, entfällt das Risiko, dass einzelne Firmware-Teile versehentlich eine falsche Variante aufrufen.

Es stellt sich die Frage, warum `minerva` nicht direkt Teil von `gnd` ist. Der Grund liegt darin, dass die Anforderungen verschiedener Produktfamilien so weit auseinandergehen können, dass das sehr einfache Dispatch-Konzept nicht mehr ausreicht und erweitert werden muss. Da `minerva` sämtliche Dispatching-Aufgaben lediglich an `gnd` oder die Applikation delegiert, lässt sich für solche Fälle problemlos eine eigene Alternative zu `minerva` bereitstellen.

# Refernz-Architektur

Im Folgenden wird die in den Beispielen verwendete Architektur beschrieben.
Eine Applikation ist eine plattformunabhängige, von Hand geschriebene Klasse (`Application`), welche in der plattform-abhängigen main-Funktion instanziiert wird. Die Module - die Empfänger aller Messages, Signale und Timeouts, welche durch die Module-ID referenziert werden - sind ebenfalls von Hand geschrieben. Das Dispatching geschieht über Convention over Configuration mittels des Funktions-Templates `gnd::dispatch`; es ist dazu nicht erforderlich, dass eine Modul-Klasse ein Interface implementiert. Es empfiehlt sich aber, dass Module von Basisklassen erben; so kann u.a. die Timer-Infrastruktur gekapselt werden.

Eine Applikation, welche nur eine Priorität und keine Signale verwendet, benötigt nur drei public-Methoden: `start`, `work` und `push` (`default`- und `deleted`-Methoden sind weggelassen):
```
class Application final {
public:
	void start() noexcept;
	void push(gnd::RawMsg const& rawMsg) noexcept;
	void work() noexcept;
};
```
`start` und `work` werden aus der main-Funktion aufgerufen, `start` nur einmal vor dem Einschalten der Interrupts, `work` danach in einer Endlosschleife, in der die gepufferten Messages und anstehende Timeouts dispatcht werden. `push` kann aus jedem Kontext aufgerufen werden; die Methode speichert die übergebene Message einfach in einem Buffer (`gnd::buffer::MessageBuffer`). Bei nur einer Priorität reicht ein einzelner Buffer aus; dieser kann ebenfalls direkt als Member von `Application` implementiert werden. Der Parameter von `push` definiert einen Empfänger und die Typ-ID der Message und referenziert einen Speicherbereich:
```
    struct RawMsg final {
        config::ModuleId receiver {};
        TypeId typeId {};
        std::uint16_t size {0U};
        void const* pData {nullptr};
    };
```
Auf eine Klasse mit Kapselung wird absichtlich verzichtet, denn dieser Typ wird nur im Scheduling eingesetzt; für das Routing muss `RawMsg::receiver` zudem nur gelesen werden.
Für `pData` wurde mit Absicht `void const*` eingesetzt, denn auf einen `void`-Pointer lässt sich keine Zeigerarithmetik anwenden, die MISRA hier untersagt.


Eine solche Applikation mit nur einer Priorität kann mit einer sehr einfachen main-Funktion auskommen:
```
namespace {
    app::Application* g_pApplication {nullptr};
}

int main() {
    psal::h533::Board::init();

    static app::Application application {};
    g_pApplication = &application;
    application.start();

    psal::h533::Board::enableInterrupts();

    while (true) {
        application.work();
    }
}

namespace minerva {
    void Dispatcher::sendRawMsg(gnd::RawMsg const& rawMsg) noexcept {
        app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
        g_pApplication->push(rawMsg);
    }
}
```
Nach der Initialisierung ruft die Endlosschleife nur noch `work` auf. Der Prozessor arbeitet dabei in dieser vereinfachten Version ununterbrochen, auch wenn nichts zu tun ist.

Die eigentliche Verbindung zwischen Sendern und `Application` stellt `Dispatcher::sendRawMsg` her. `minerva` deklariert diese Methode nur und überlässt ihre Definition der Applikation, die sie genau einmal implementiert. Der Linker verbindet so den Aufruf in `minerva` mit der Implementierung im Produkt; diese Link-Time-Polymorphie kommt ohne virtuelle Methoden und ohne Registrierung zur Laufzeit aus. Aufgerufen wird `sendRawMsg` ausschliesslich von `Dispatcher::sendMsg`.

Module können direkt als Member von `Application` implementiert werden, im Sinne einer Objektkomposition. Es ist aber bei komplexeren Applikationen sinnvoll, `Application` weiter zu strukturieren. So besitzt in example1 und example2 `Application` die beiden Member `ApplicationHighPrio` und `ApplicationLowPrio`, welche ihrerseits die Module besitzen.

Damit das Routing der Messages, Signale und Timeouts nicht fehleranfällig von Hand geschrieben werden muss, können in den `kojin`-Definitionen Modul-Gruppen definiert werden. Für jede solche Gruppe wird dann ein `struct` generiert, etwa in example2 für die Module hoher Priorität:
```
struct HighPrioModules final {
    app::Stts22hModule stts22hModule;
    app::Lps22dfModule lps22dfModule;
    app::Sht40Module sht40Module;
    app::Lsm6dsv16xModule lsm6dsv16xModule;
};
```

Zusätzlich wird eine statische Klasse `HighPrioModulesDispatch` generiert, welche das Routing implementiert, z.B. für Messages:
```
static void route(HighPrioModules& modules, gnd::RawMsg const& rawMsg) noexcept;
```

Diese erhält über `rawMsg` eine Message und ruft mittels `gnd::dispatch` die passende (potentiell überladene) `handleMsg`-Methode des Moduls auf. Existiert keine passende Methode, dann kommt es zu einem Assert. Dies ist in jedem Fall sinnvoll, denn die Applikation kompiliert gar nicht, wenn versucht wird, einem Modul eine Message zu schicken, die es nicht verarbeitet. Dies wird durch von `kojin` generierte Type-Traits (siehe `TypeIdOf`) ermöglicht, welche in `gnd::dispatch` mit einem `static_assert` überprüft werden:
```
template <typename TMsg, typename THandler>
inline void dispatch(RawMsg const& rawMsg, THandler& handler) noexcept {
    static_assert(std::is_trivially_copyable_v<TMsg>, "TMsg must be trivially copyable");
    static_assert(std::is_standard_layout_v<TMsg>, "TMsg must be standard layout");
    static_assert(TypeIdOf<TMsg>::kValue != TypeId {}, "type id 0 is reserved");

    bool const matches {(rawMsg.typeId == TypeIdOf<TMsg>::kValue) && (rawMsg.size == sizeof(TMsg))};

    gnd_dispatcher_assert(matches, rawMsg.receiver, rawMsg.typeId);

    TMsg msg {};
    internal::CopyBytes::copyBytes(&msg, rawMsg.pData, sizeof(TMsg));
    handler.handleMsg(msg);
}
```

Mit `internal::CopyBytes::copyBytes` wird dabei mittels `memcpy` der über `RawMsg` referenzierte Blob in eine `TMsg`-Instanz auf dem Stack kopiert. Dieser Kopier-Vorgang ist erforderlich, da eine alternative Lösung – etwa mit `reinterpret_cast` – nicht MISRA-konform wäre. Für das `memcpy` ist eine MISRA-Deviation erforderlich (siehe `misra-deviations.md`). Der Zugriff auf die statische Klasse `CopyBytes` ist eingeschränkt, sodass nur das obige `dispatch`-Template und die `MessageBuffer`-Klasse auf `CopyBytes::copyBytes` Zugriff haben.

Ein grosser Vorteil der generierten Modulgruppen-Structs wie `HighPrioModules` ist, dass diese per Aggregat-Initialisierung beliebig initialisiert werden können; der generierte Code muss die Konstruktor-Parameter nicht kennen, so z.B. in `ApplicationHighPrio` von example2:
```
kojin::HighPrioModules m_modules {Stts22hModule {m_timeoutManager, m_i2c1Bus},
                                  Lps22dfModule {m_timeoutManager, m_i2c1Bus},
                                  Sht40Module {m_timeoutManager, m_i2c1Bus},
                                  Lsm6dsv16xModule {m_timeoutManager, m_i2c1Bus}};
```

# Devcontainer

Die Toolchain läuft in einem Container (WSL 2 + Docker): Ubuntu 26.04 LTS mit der STM32CubeCLT 1.23.0 (Firmware), Clang 22 (alles, was auf dem PC läuft) und Python mit den Paketen der Tools. Auf Windows braucht es nur VS Code, WSL, Docker und für das Board usbipd-win; Compiler, CMake oder Python werden dort nicht gebraucht (ausser für den [msgflow-Viewer](tools/msgflow_viewer/README.md)). Beschrieben in [.devcontainer/Dockerfile](.devcontainer/Dockerfile).

## Einrichten

Ist WSL 2 mit einer Linux-Distribution (Debian, Ubuntu oder eine andere) schon eingerichtet, weiter bei Punkt 5. Erprobt ist Debian 13 mit Docker Engine.

**Windows 11 ohne WSL**:

1. **Virtualisierung prüfen**: Task-Manager → *Leistung* → *CPU*, dort muss *Virtualisierung: Aktiviert* stehen. Sonst im BIOS/UEFI einschalten (Intel VT-x bzw. AMD-V/SVM, die Bezeichnung hängt vom Hersteller ab).
2. **WSL mit Debian installieren** (PowerShell als Administrator):

   ```
   wsl --install -d Debian --name Devcontainers
   ```

   Verlangt Windows einen Neustart (WSL und die VM-Plattform werden dabei eingeschaltet), neu starten und den Befehl nochmals ausführen. Bricht der Download mit `WININET_E_TIMEOUT` ab: nochmals versuchen, oder das Image im Browser herunterladen (Link `Amd64Url` des Eintrags *Debian* in [Microsofts Liste der Distributionen](https://raw.githubusercontent.com/microsoft/WSL/master/distributions/DistributionInfo.json)) und mit `wsl --install --from-file <Datei>.wsl --name Devcontainers` installieren.
3. **Linux-Benutzer anlegen**: beim ersten Start (`wsl -d Devcontainers`) fragt Debian nach Benutzername (klein geschrieben, z.B. der Vorname) und Passwort (für `sudo`; beim Tippen erscheinen keine Zeichen). Meldet ein anderes Fenster *Warten auf den Abschluss des OOBE-Befehls*, läuft diese Abfrage schon in einem anderen Fenster.
4. **VS Code** (PowerShell): `winget install --exact Microsoft.VisualStudioCode` oder von [code.visualstudio.com](https://code.visualstudio.com/).

**In der Linux-Distribution** (Shell: PowerShell → `wsl -d <Distribution>`, die Eingabezeile endet mit `$`):

5. **WSL 2 prüfen**: in PowerShell `wsl -l -v`, bei der Distribution muss unter VERSION `2` stehen.
6. **systemd einschalten**, damit Docker automatisch startet: in `/etc/wsl.conf` muss stehen

   ```
   [boot]
   systemd=true
   ```

   (bei neueren Debian- und Ubuntu-Images schon gesetzt). Danach in PowerShell `wsl --shutdown` und die Distribution neu öffnen.
7. **Docker**, eine der beiden Varianten:
   - **Docker Engine** in der Distribution nach der Anleitung für die Distribution auf [docs.docker.com/engine/install](https://docs.docker.com/engine/install/) (für Debian: [docs.docker.com/engine/install/debian](https://docs.docker.com/engine/install/debian/), Abschnitt *Install using the apt repository*), danach `sudo usermod -aG docker $USER`, `wsl --shutdown`, neu öffnen und testen mit `docker run --rm hello-world`.
   - **Docker Desktop** (falls ohnehin installiert): unter *Settings → Resources → WSL integration* die Distribution einschalten.
8. **Git** in der Distribution (bei Debian: `sudo apt install -y git`), dann `git config --global user.name "…"` und `git config --global user.email "…"`. Für `git push` die Anmeldung von Windows mitbenutzen, so braucht es in Linux keine eigenen Zugangsdaten für GitHub (Git Credential Manager von Git for Windows):

   ```
   git config --global credential.helper "/mnt/c/Program\ Files/Git/mingw64/bin/git-credential-manager.exe"
   ```

9. **Klonen im Linux-Dateisystem**, nicht unter `/mnt/c` (Zugriffe über die Grenze Windows/Linux sind langsam):

    ```
    mkdir -p ~/git && cd ~/git && git clone https://github.com/noloops/gnd.git
    ```

10. **Installer der STM32CubeCLT** (ST-Konto nötig): *STM32CubeCLT-DEB* 1.23.0 von [st.com](https://www.st.com/en/development-tools/stm32cubeclt.html) herunterladen und die Datei unverändert in den Klon legen:

    ```
    mkdir -p ~/git/gnd/.devcontainer/downloads
    cp /mnt/c/Users/<Windows-Benutzer>/Downloads/stm32cubeclt_1.23.0-Lin-Deb-x86_64.sh.zip ~/git/gnd/.devcontainer/downloads/
    ```

    Nicht eingecheckt; das Dockerfile prüft die SHA-256. Das Image enthält damit die STM32CubeCLT und wird nur lokal gebaut, nicht veröffentlicht (ST-Lizenz SLA0048).

**In VS Code** (Windows):

11. **Erweiterungen**: *Remote Development* (enthält WSL und Dev Containers), optional *Container Tools* (zeigt Images und Container).
12. **Container öffnen**: unten links `><` → *Connect to WSL using Distro…* → die Distribution; *File → Open Workspace from File* → `~/git/gnd/gnd.code-workspace`; dann F1 → *Dev Containers: Reopen in Container*. Der erste Build dauert einige Minuten.
13. **Nach dem Build**: zeigt eine Erweiterung in der Erweiterungsansicht *Restart Required* (z.B. Debug Tracker, eine Abhängigkeit von Cortex-Debug), diesen Knopf drücken.
14. **Test**: im CMake-Tab `gnd_tests` mit dem Preset `Debug` wählen, bauen, Tests ausführen.

**Nur für das Nucleo-Board**:

15. **usbipd-win** (PowerShell als Administrator): `winget install --exact dorssel.usbipd-win`, danach eine neue PowerShell öffnen.
16. **Board freigeben**, einmalig (PowerShell als Administrator, Board angeschlossen): `usbipd bind --hardware-id 0483:3754` (ST-LINK V3 des NUCLEO-H533RE; für ein anderes Board die ID aus `usbipd list`).
17. **udev-Regel** in der Distribution, einmalig, damit der Benutzer des Containers den ST-LINK ohne root öffnen darf:

    ```
    sudo cp ~/git/gnd/.devcontainer/wsl/49-stlink.rules /etc/udev/rules.d/
    sudo udevadm control --reload-rules && sudo udevadm trigger
    ```

**Optional**:

18. **msgflow-Viewer** unter Windows: [tools/msgflow_viewer/README.md](tools/msgflow_viewer/README.md).
19. **Arbeitsspeicher von WSL begrenzen** (z.B. auf Laptops mit 16 GB): `C:\Users\<Windows-Benutzer>\.wslconfig` mit

    ```
    [wsl2]
    memory=6GB

    [experimental]
    autoMemoryReclaim=gradual
    sparseVhd=true
    ```

    (wirkt nach `wsl --shutdown`).

### Arbeiten

VS Code mit der WSL-Distribution verbinden, `gnd.code-workspace` im Klon öffnen, *Dev Containers: Reopen in Container*. Im Container liegt der Klon unter `/workspaces/gnd`.

Nach jedem Neubau des Containers (*Dev Containers: Rebuild Container*, nötig nach Änderungen in `.devcontainer/`) installiert VS Code die Erweiterungen neu; bei *Restart Required* wie in Punkt 13 den Knopf drücken, sonst startet Cortex-Debug nicht ("GDB executable \"undefined-gdb\" was not found").

### Nucleo-Board

Das Board (ST-LINK und serielle Konsole) kommt mit [usbipd-win](https://github.com/dorssel/usbipd-win) von Windows nach WSL; der Container sieht es dann ohne Neustart. Einrichten: Punkte 15 bis 17.

Nach jedem Einstecken (PowerShell, ohne Administrator): `usbipd attach --wsl --hardware-id 0483:3754`. Solange das Board an WSL hängt, sieht Windows es nicht (auch nicht seinen COM-Port). Zurück an Windows: `usbipd detach --hardware-id 0483:3754` oder Board ausstecken.

Im Container: Debuggen mit *H533: active CMake project*, serielle Konsole mit dem Task *serial: Nucleo console* (115200 Baud, beenden mit Ctrl+A, Ctrl+X).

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

Das realistische Beispiel [projects/example1](projects/example1) läuft auch auf dem Nucleo-H533RE (LED, Taster, serielle Konsole über USB). Benötigt wird die STM32CubeCLT 1.23.0 (im Devcontainer installiert, Umgebungsvariable `STM32CLT_PATH`); sie liefert Compiler, CMake, Ninja, ST-LINK_gdbserver und SVD-Datei. In VS Code: CMake Tools, Cortex-Debug und clangd (installiert der Devcontainer), keine ST-Extension. Flashen und Debuggen: [Nucleo-Board](#nucleo-board). Das CMake-Projekt der Firmware liegt in [projects/example1/example1_h533](projects/example1/example1_h533):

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
