# example1 – realistisches Beispiel (PC und Nucleo-H533RE)

## 1. Ziel

Ein Beispiel, das zeigt, wie ein Produkt auf gnd aufgebaut wird. Es läuft:

- auf dem **PC**: Simulation, Unit-Tests der Module
- auf einem **Nucleo-H533RE**: STM32H533RE, Cortex-M33

Es dient zugleich als Vorlage für echte Projekte. Gegenüber `projects/pc_basic` kommen hinzu:

- zwei Prioritätskontexte
- ein produktspezifischer Abstraction-Layer (PSAL)
- Treiber, die aus Interrupts Messages senden
- eine Hauptschleife mit Schlafmodus

## 2. Entschiedene Punkte

| Thema | Entscheidung |
|---|---|
| Schichten | Wiederverwendbare Libraries unter `extern/` (`gnd`, `minerva`, `minerva-h533`); produktspezifisch unter `projects/example1/`: PSAL-Schnittstelle, PSAL-Implementierung, App, Module. |
| gnd | Bleibt eine (fast) reine Klassen-Bibliothek. Der Dispatcher gehört **nicht** zu gnd. |
| Dispatcher | Eigene Library `extern/minerva`. `Dispatcher::sendMsg<T>()` heisst „diese Message soll dispatcht werden“: Sie wird gepuffert und später per `gnd::dispatch<T>()` verarbeitet. Der Name ist bewusst analog zu `dispatch()`. |
| Rückgabe | `sendRawMsg()` gibt nichts zurück (fire and forget). Ist ein Buffer halb voll, kann die Applikation einen Treiber als Notmassnahme drosseln; das kommt ausdrücklich von oben. |
| Message-Typen | Messages, die Treiber in Callbacks verwenden, sind in `extern/minerva` definiert. Messages der Applikation liegen in `projects/example1/src/app/messages`. |
| High-Prio auslösen | Das PSAL setzt PendSV in `Dispatcher::sendRawMsg()` nach dem `push()`, wenn der High-Prio-Kontext Arbeit hat (`isHighPrioIdle()` unter `CriticalSection`), auch im Interrupt-Kontext. `sendSignal()` (example2) setzt PendSV ohne Prüfung, weil dort nur High-Prio-Module Signale empfangen. Andere Strategien sind möglich, z.B. immer PendSV setzen (ein leerer Durchlauf von `workHighPrio()` ist harmlos). Die Applikation ruft dafür nichts vom PSAL auf. Kann die Hauptschleife nicht schlafen, setzt sie PendSV ebenfalls (siehe 4.3). Einen Zähler oder eine Warnung dafür gibt es nicht; echte Hänger deckt der Watchdog ab. |
| Schlafen | Vor `__WFI()` wird nur die Low-Prio-Queue geprüft, und zwar mit gesperrten Interrupts (siehe 4.3). Timeouts dürfen um bis zu einen Tick verzögert werden; reicht das nicht, wird der Tick verkürzt. |
| Application | Konvention: Jede Applikation hat eine Klasse `app::Application` mit `start()`, `push()`, `work()`, `workHighPrio()`. Der PSAL besitzt `main()`, legt die einzige Instanz an und ruft sie auf; die Applikation ist eine reine Klassen-Bibliothek. |
| Zugriffsschutz | Statische Klassen mit privaten Methoden, Zugriff per `friend` (Muster aus `CopyBytes`); keine Deviation unter MISRA C++:2023. |
| Treiberzugriff | Der Treiber-Code (`minerva-h533`) wird nur vom PSAL (`targets/h533/psal`) verwendet. Die Applikation sieht ausschliesslich statische Fassaden in `src/psal`; `targets/h533` ist nur im Include-Pfad von `PROJECT_PLATFORM`. |

## 3. Ordnerstruktur

```
extern/
    gnd/src/gnd/        # Klassen-Bibliothek (Asserts, Status, TypeId, RawMsg, Buffer, Timer, dispatch)
    minerva/src/minerva/  # namespace minerva
        Dispatcher.h            # statische Klasse, nur Header (sendMsg<T> -> sendRawMsg)
        DriverMsgs.h            # POD-Messages, die Treiber in Callbacks senden
    minerva-h533/targets/h533/minerva/drv/  # namespace minerva::drv – Treiber-Klassen fuer STM32H533
    minerva-h533/third_party/st/ # CMSIS (Startup, SystemInit, IRQn_Type, NVIC); von der MISRA-Analyse ausgenommen (siehe 7)
projects/example1/
    config/                     # Config fuer gnd/minerva/minerva-h533: ErrorId, ScopeId, SignalId, Messages; ModuleId und TypeIds generiert
    src/psal/                    # PSAL-Schnittstelle: HighPrioLock, Peripherie-Fassaden
    src/app/app/                # Application, ApplicationHighPrio, ApplicationLowPrio
    src/app/modules/            # Module und Hilfsklassen; je Modul eine <Modul>.def.txt
    src/app/messages/           # Messages der Applikation
    src/app/kojin/              # generiert, namespace kojin: MsgDispatch (handleRawMsg() pro Modul), Structs und Dispatch-Klassen der Gruppen, KojinAsserts, GndVersion
    targets/h533/psal/           # PSAL Nucleo-H533RE: main, getTick, Assert-Hook, Fassaden -> minerva-h533, init_stubs.c
    targets/sim/psal/            # PSAL Konsolen-Simulation (Terminal): main, Echtzeit-Tick, Tastatur (Keyboard), Fassaden ohne Hardware
    cmake/                      # Example1Sources.cmake: plattformunabhaengige Quellen, von allen Builds eingebunden
    example1_h533/              # CMake-Projekt der Firmware Nucleo-H533RE (arm-none-eabi), Linker-Skript
    example1_sim/               # CMake-Projekt der Simulation (Clang)
    example1_tests/             # CMake-Projekt und Unit-Tests der Module und PSAL-Hilfsklassen (PC)
    kojin.def.txt               # Eingabe für kojin, bindet die <Modul>.def.txt ein ($Include)
```

**Abhängigkeitsregeln** (Richtung von oben nach unten, nie umgekehrt):

```
modules  ->  src/psal, app/messages, minerva, gnd
app/app  ->  modules, src/psal, minerva, gnd
targets/h533/psal ->  src/psal, minerva-h533, minerva, gnd, extern/minerva-h533/third_party
minerva-h533  ->  minerva, gnd, extern/minerva-h533/third_party
minerva  ->  gnd
```

Die Libraries in `extern/` binden sich per Konvention ein (`#include "gnd/RawMsg.h"`) und lesen die Config der Applikation über den Include-Pfad (`config/…`). Sie werden deshalb pro Applikation gebaut, wie gnd heute schon.

## 4. Laufzeitmodell

### 4.1 Kontexte

| Kontext | Wer läuft dort | Buffer / Timer |
|---|---|---|
| Interrupts | Treiber (`minerva-h533`), 1-ms-Tick | – (senden nur über `Dispatcher::sendMsg`) |
| PendSV (High-Prio) | `Application::workHighPrio()` → `ApplicationHighPrio` | eigener `BipMsgBuffer`, eigener `TimeoutManager` |
| Main (Low-Prio) | `Application::work()` → `ApplicationLowPrio` | eigener `BipMsgBuffer`, eigener `TimeoutManager` |

- Jeder `TimeoutManager` wird nur aus seinem eigenen Kontext bedient (ohne Sperre).
- Die Buffer haben mehrere Producer und einen Consumer und sind mit `CriticalSection` geschützt.
- Ein Modul startet Timer nur über seine Modul-Basisklasse, die den Manager des eigenen Kontexts kennt. So kann ein Low-Prio-Modul keinen High-Prio-Timer starten.

### 4.2 Message-Fluss

```
Treiber (ISR) / Modul
    -> minerva::Dispatcher::sendMsg<kReceiver>(msg)       // template, prueft Typ und Receiver via makeRawMsg
    -> Dispatcher::sendRawMsg(rawMsg)                              // im PSAL definiert (main.cpp), leitet weiter an
    -> Application::push(): ModuleId-Bereich -> ApplicationHighPrio oder ApplicationLowPrio
    -> push() in den Buffer des Kontexts
       danach setzt sendRawMsg() PendSV, wenn der High-Prio-Kontext Arbeit hat
    -> im Kontext: peek() -> Modul anhand receiver -> handleRawMsg() -> switch typeId -> dispatch<T>() -> release()
```

- **Verteilen nach Bereichen:** Die ModuleIds jedes Kontexts sind aufeinanderfolgend, damit `Application::push()` keinen `switch` über alle Module braucht. `config/ModuleId.h` ist generiert; die Bereichsgrenzen stehen als `kModuleIdFirst`/`kModuleIdLast` in den generierten Dispatch-Klassen und werden direkt als `config::ModuleId` verglichen, siehe [kojin](../extern/kojin/README.md).
- **Konvention (umgesetzt):** Jedes Modul hat ein `handleRawMsg(RawMsg const&)`, das selbst über die `typeId` verzweigt und `dispatch<T>(rawMsg, *this)` aufruft. Eine unbekannte Message führt zu `kojin_assert(…, UnexpectedMessage)` (Scope `KojinScope`). Die Kontexte verteilen dann nur nach `receiver`, und das Wissen über Message-Typen bleibt beim Modul. `handleRawMsg()` und das Verteilen nach `receiver` sind generiert: `ApplicationHighPrio` und `ApplicationLowPrio` halten die Module im generierten Struct (`kojin::HighPrioModules` bzw. `kojin::LowPrioModules`, per Aggregatinitialisierung) und rufen die generierte Dispatch-Klasse auf; von Hand bleiben Buffer, `TimeoutManager`, `work()` und die Konstruktor-Argumente der Module, siehe [kojin](../extern/kojin/README.md).
- **Generierung:** `config/ModuleId.h`, `config/TypeIds.h` und die Dateien in `src/app/kojin/` werden aus `kojin.def.txt` und den Moduldefinitionen `<Modul>.def.txt` erzeugt (Task `kojin: example1`, Skript `extern/kojin/kojin.py`, braucht nur ein installiertes Python 3). Format, Regeln und Konventionen: [kojin](../extern/kojin/README.md) und der Docstring des Skripts. Kurz:

  ```text
  # kojin.def.txt
  $Config config/
  $Kojin src/app/kojin/
  $IncludePath src/
  $IncludePath ./

  $Group HighPrioModules
  $Include src/app/modules/ButtonModule.def.txt

  # src/app/modules/ButtonModule.def.txt, neben ButtonModule.h
  $Module app::ButtonModule
      $Timeouts
      minerva::InputChanged
  ```

  - Jedes Modul hat seine Definition neben seinen Quellen. So können mehrere Programme, z.B. ein Testprogramm, dieselben Module einbinden; `TypeIds.h` und `MsgDispatch` entstehen pro Programm und enthalten genau die eingebundenen Module.
  - **Keine Vererbung:** Eine Definition listet alle Messages, die die konkrete Klasse empfängt, auch die geerbten Handler (z.B. die von `SensorModule` in example2).
  - Die TypeIds werden ab 1 fortlaufend vergeben, in der Reihenfolge des ersten Vorkommens. Sie werden nirgends gespeichert oder übertragen und dürfen sich deshalb ändern.
  - Alle Dateien werden vollständig generiert, auch ihre Includes, und nur geschrieben, wenn sich ihr Inhalt ändert. Die Message-Header bindet `MsgDispatch.cpp` über `config/Messages.h` ein (von Hand gepflegt).

### 4.3 Hauptschleife (im PSAL)

```cpp
int main() {
    Board::init();
    static app::Application application {};
    g_pApplication = &application;      // fuer PendSV_Handler() und Dispatcher::sendRawMsg()
    application.start();
    Board::enableInterrupts();
    while (true) {
        application.work();
        gnd::CriticalSection const lock {};
        if (!application.isHighPrioIdle()) {
            SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;   // High-Prio-Arbeit liegt an: PendSV (erneut) setzen
        } else if (application.isLowPrioIdle()) {
            __WFI();    // beide Kontexte leer; wacht auch mit gesperrten Interrupts bei anstehendem Interrupt auf
        } else {
            // nur Low-Prio-Arbeit: gleich die nächste Runde work(), ohne PendSV
        }
    }                   // Ende der CriticalSection: ein anstehender Interrupt läuft jetzt
}
```

`Application::work()` holt einen Zeitstempel pro Durchlauf (`getTick()`) und verarbeitet alle Low-Prio-Messages und alle bis dahin abgelaufenen Low-Prio-Timer.

`Application::workHighPrio()` (aus `PendSV_Handler()` in `main.cpp`) verarbeitet die High-Prio-Messages und die High-Prio-Timeouts. Der 1-ms-Tick-Interrupt (TIM2) setzt jede Millisekunde PendSV, damit die High-Prio-Timeouts geprüft werden.

- **Schlafen nur bei leeren Buffern:** `Application` besitzt zwei `gnd::buffer::IdleManager`, einen pro Kontext, und gibt sie per Konstruktor an `ApplicationHighPrio` bzw. `ApplicationLowPrio` weiter, die sie ihren Buffern übergeben. Jeder so angelegte `MessageBuffer` und `SignalBuffer` hat einen `IdleGuard` mit einem Bit in der Maske seines Managers. Er setzt es in `push()` und löscht es, sobald der Buffer leer ist, jeweils unter der `CriticalSection` des Buffers. `isHighPrioIdle()` und `isLowPrioIdle()` prüfen nur noch, ob die jeweilige Maske 0 ist. Es gibt keinen globalen Zustand; die Manager sind normale Member, vor den Kontexten deklariert (zuerst erzeugt, zuletzt zerstört).
- **Rennen vor dem Schlafen:** Durch die `CriticalSection` zwischen der Prüfung und `__WFI()` geht keine Message verloren. Die Hauptschleife verwendet dafür wie überall `gnd::CriticalSection` statt `__disable_irq()`/`__enable_irq()`; diese stehen nur in der Implementierung der `CriticalSection` und im Assert-Hook.
- **High-Prio-Buffer:** Liegt dort eine Message oder ein Signal, steht PendSV normalerweise ohnehin an; die Hauptschleife setzt es nur zur Absicherung erneut. Ginge ein Trigger verloren, läuft die Arbeit so direkt nach der `CriticalSection` statt erst beim nächsten Tick (höchstens 1 ms später). Ist nur der Low-Prio-Kontext belegt, läuft gleich die nächste Runde `work()`, ohne unnötigen PendSV.
- **Ausnahmen:** Jeder Buffer braucht einen `IdleManager`. Ein Buffer, den keine schlafende Schleife leert, bekommt einen eigenen Manager, den niemand abfragt; so verhindert er den Schlaf nie.
- **Debuggen:** Jeder Buffer erhält das niedrigste freie Bit seines Managers (höchstens 32 pro Manager). Weil alle Buffer beim Start in derselben Reihenfolge entstehen, hat ein Buffer immer dasselbe Bit.
- **Timeouts:** Sie wecken über den 1-ms-Tick und werden höchstens um einen Tick verzögert.

### 4.4 Watchdog (geplant, Phase 6)

Noch nicht umgesetzt. Entwurf: `WatchDog::trigger()` ist privat; Zugriff hat per `friend` nur die zuständige App-Klasse. Wird nur in der Low-Prio-Schleife getriggert, bleibt ein hängender PendSV-Kontext unbemerkt. Vorschlag: Beide Kontexte setzen ein Lebenszeichen, und getriggert wird nur, wenn beide sich gemeldet haben.

### 4.5 HighPrioLock

`psal::HighPrioLock` (`src/psal/HighPrioLock.h`) sperrt für seine Lebensdauer nur den High-Prio-Kontext, nicht alle Interrupts wie `gnd::CriticalSection`. Gedacht ist es für Daten, die sich ein Low-Prio-Modul mit einem High-Prio-Modul teilt. Treiber-Interrupts laufen weiter; gegen sie hilft nur `CriticalSection`. Die Klasse gehört zur Applikation, nicht zu gnd.

- **Nur im Low-Prio-Kontext:** Der High-Prio-Kontext wird vom Low-Prio-Kontext ohnehin nicht unterbrochen. Ein Assert (`AppAssertId::HighPrioLockInInterrupt`) prüft das: auf dem Board `IPSR == 0`, in der Simulation „High-Prio läuft nicht“.
- **Nucleo:** BASEPRI auf die Priorität von PendSV. Der Wert wird zur Compile-Zeit aus `Board::kPendSvPriority` berechnet (`15 << (8 - __NVIC_PRIO_BITS)` = `0xF0`). Voraussetzung: BASEPRI wird für nichts anderes verwendet, und kein Interrupt teilt sich die Priorität von PendSV; `Board.cpp` prüft das per `static_assert`.
- **Verschachteln:** Der Konstruktor merkt sich den alten BASEPRI-Wert im Member und setzt `BASEPRI_MAX` (hebt die Sperre nur an), der Destruktor schreibt den alten Wert zurück. Es braucht keinen Zähler und keinen globalen Zustand. Ein anstehender PendSV läuft direkt danach.
- **Kein `__ISB()`:** wie bei `CriticalSection`. Sperren wirkt sofort; nach dem Freigeben kommt PendSV beim Cortex-M33 nach wenigen Takten. Braucht man eine garantierte Reihenfolge, gehört das ISB in beide Klassen.
- **Simulation:** `Dispatcher::sendRawMsg()` ruft über `Simulation::requestHighPrio()` `workHighPrio()` sofort auf wie PendSV, auch mitten in einem Low-Prio-Handler. Ist ein `HighPrioLock` aktiv oder läuft der High-Prio-Kontext schon, wartet die Anfrage bis zum Ende der Sperre bzw. des Durchlaufs.
- **Tests:** Die Test-PSAL hält nur ein Flag und zählt, wie viele Messages unter der Sperre gesendet wurden.

**Demo:** `g` (good) und `b` (bad) auf der Konsole. `ConsoleModule` gibt die erste Hälfte einer Zeile aus, sendet `HighPrioTextModule` die Message `PrintHighPrioText` und gibt die zweite Hälfte aus. `HighPrioTextModule` (High-Prio) gibt einen festen Text aus.

```
g: low-prio line, first half ... second half
HIGH-PRIO TEXT
b: low-prio line, first half ... HIGH-PRIO TEXT
second half
```

Bei `g` hält `ConsoleModule` einen `HighPrioLock`: Der High-Prio-Text folgt nach der ganzen Zeile. Bei `b` unterbricht der High-Prio-Kontext sofort und zerreisst die Zeile. Auf dem Board ist das zugleich ein echtes Datenrennen: `Uart::write` prüft erst, ob im FIFO Platz ist, und schreibt danach; füllt der High-Prio-Kontext den FIFO genau dazwischen, geht ein Byte verloren.

## 5. Dispatcher (`extern/minerva`)

```cpp
namespace minerva {
    class Dispatcher final {
    public:
        template <config::ModuleId kReceiver, typename TMsg>
        static void sendMsg(TMsg const& msg) noexcept {
            sendRawMsg(gnd::makeRawMsg<kReceiver>(msg));    // alle Pruefungen in makeRawMsg
        }
    private:
        static void sendRawMsg(gnd::RawMsg const& rawMsg) noexcept;   // Definition in der Applikation
    };
}
```

- **Nur ein Header:** Polymorphie über die Link-Zeit, wie bei `CriticalSection` und dem Assert-Hook.
- **Erweiterbar:** Zusätzliche Varianten (z.B. ein Enum-Argument für ein Detail) kommen projektspezifisch hinzu, ohne gnd zu berühren.
- **Treiber-Messages:** Die POD-Messages der Treiber-Callbacks liegen hier. Ihre TypeIds registriert die Applikation zentral in `config/TypeIds.h`.

## 6. PSAL

**Schnittstelle (`src/psal`)**, alles statische Klassen:

| Klasse | Inhalt |
|---|---|
| `HighPrioLock` | RAII-Sperre nur für den High-Prio-Kontext (öffentlich, siehe 4.5) |
| `WatchDog` (geplant, Phase 6) | `trigger()` (privat); `friend` für die zuständige App-Klasse |
| Peripherie-Fassaden | z.B. `PressureSensorTimer::start()/stop()` (privat); `friend` für das nutzende Modul |

**Implementierung Nucleo (`targets/h533/psal`):**
- `main()` mit der Hauptschleife
- **Tick:** TIM2 läuft mit Prescaler 0 und einem Reload-Wert für 1 ms (`ARR = 32 MHz / 1000 - 1`). Der Update-Interrupt zählt einen Software-Zähler hoch (`minerva::drv::TickTimer`, `volatile std::uint32_t`); `gnd::timer::getTick()` liest diesen Zähler. Das Lesen eines 32-Bit-Werts ist atomar, und der Überlauf nach 2^32 ms passt zu `Tick`.
- **Aufwecken für Timeouts:** Derselbe Update-Interrupt weckt jede Millisekunde aus `__WFI()` und setzt PendSV, damit `workHighPrio()` die High-Prio-Timeouts prüft. Der SysTick wird nicht konfiguriert.
- Assert-Hook (`core_assert_hook`)
- `CriticalSection`, `HighPrioLock` (BASEPRI)
- Fassaden; dahinter stecken Instanzen aus `minerva-h533`, die mit ihren Empfängern (`ModuleId`) konstruiert werden.
- Interne Header (`psal/Board.h`) liegen im Ordner selbst; `targets/h533` ist nur im Include-Pfad von `PROJECT_PLATFORM`. Hilfsklassen werden mit Unit-Tests auf dem PC getestet.

**Hardware im Beispiel** (aus der Vorlage `stExample2`, CubeMX-Projekt für Nucleo-H533RE):

| Funktion | Hardware | Hinweis |
|---|---|---|
| Taster | USER-Button, PC13, EXTI13 | Interrupt → Treiber → `Dispatcher::sendMsg` |
| LED | LED_GREEN (BSP) | über eine Fassade, z.B. von einem Low-Prio-Timer geschaltet |
| Serielle Verbindung | USART2, PA2 (TX) / PA3 (RX), AF7, über den ST-LINK als virtueller COM-Port, 115200 8N1 | Empfang per Interrupt → Message; Senden aus der Applikation |
| Tick | TIM2, Update-Interrupt jede ms, Software-Zähler | `getTick()` |
| High-Prio-Kontext | PendSV, Priorität 15 | wird in der Vorlage bereits verwendet |
| Wecken | TIM2-Update-Interrupt, jede ms, Priorität 4 | weckt aus `__WFI()`, setzt PendSV für High-Prio-Timeouts; kein SysTick |
| Takt | HSI 64 MHz / 2 = 32 MHz | |

**Module und Services:** Module erhalten Services per Referenz im Konstruktor. Services, die im PSAL leben (z.B. eine Mittelung von Sensorwerten im Interrupt), stehen über eine statische Fassade mit `friend`-Zugriff zur Verfügung.

**Simulation (`targets/sim/psal`, Projekt `sim/`):**
- Konsolenprogramm für das Terminal des Devcontainers. Der Tick läuft in Echtzeit (1 Tick = 1 ms Wanduhrzeit); hält der Debugger das Programm an, bleibt die simulierte Zeit stehen (wie auf dem Board).
- Interrupts werden durch direkte Aufrufe in der Simulation ersetzt: Tasten werden zu Treiber-Messages, der 1-ms-Tick stösst den High-Prio-Kontext an. Der High-Prio-Kontext läuft wie PendSV sofort, sobald er angestossen wird, auch mitten in einem Low-Prio-Handler (ausser unter `HighPrioLock`, siehe 4.5).
- Damit laufen Applikation und Module unverändert auf dem PC.
- Bedienung (ohne Echo, ohne Enter):
  - F1 = Klick auf den Taster (100 ms gedrückt, länger als die Entprellzeit)
  - F2 = Störimpuls (80 % der Entprellzeit gedrückt), den die Entprellung ausfiltern muss
  - Esc = beenden
  - jede andere Taste geht mit angehängtem CR an die serielle Schnittstelle, wie bei einem Terminal. Was ein Befehl ist, entscheidet `ConsoleModule`.
- Ausgabe: Die seriellen Antworten erscheinen normal. Der LED-Zustand steht als einzelnes Zeichen am Ende der letzten Zeile (`O` = an, `X` = aus) und wird bei jeder Ausgabe nach unten mitgenommen.

## 7. Hardware-Zugriff: HAL, LL oder RAL

Der STM32H533 hat einen **Cortex-M33** (Armv8-M Mainline). Für das Nucleo-Board gilt deshalb `-mcpu=cortex-m33`; die bisherigen ARM-Checks liefen mit `cortex-m4`.

**Stand der Vorlage `stExample2`:**
- HAL plus BSP (`stm32h5xx_nucleo.c`) für LED, Taster und COM1, `printf` über `syscalls.c`.
- LL-Header sind für GPIO, TIM, EXTI, RCC, PWR, DMA und Cortex vorhanden, für USART aber nicht (`stm32h5xx_ll_usart.h` fehlt).
- In der Toolchain-Datei steht `-mfpu=fpv4-sp-d16`. Für den Cortex-M33 passt `fpv5-sp-d16`.
- `printf`/`<cstdio>` verbietet MISRA C++:2023 (Rule 30.0.1). Die Ausgabe über die serielle Verbindung läuft im Beispiel über einen eigenen kleinen Formatierer im Treiber bzw. im PSAL.

| Variante | Bewertung |
|---|---|
| **HAL** (CubeMX) | Nur provisorisch, als Startpunkt aus dem CubeMX-Demo. Gross, mit Callbacks und `void*`-Handles; passt nicht zum Stil des Frameworks. |
| **LL** (STM32CubeH5) | Anfangs verwendet: dünn, meist Inline-Funktionen auf CMSIS-Registern, BSD-3-Lizenz. Inzwischen durch die eigene RAL ersetzt und entfernt. |
| **CMSIS-Device-Header** (`stm32h533xx.h`) + eigener schlanker Zugriff | Minimal und offiziell. Für einfache Peripherie (GPIO, Timer) reicht das; komplexe Peripherie (Takt, USB) bleibt bei LL. |
| **Community-RAL** | Nur nach Prüfung von Lizenz, Pflegezustand und MISRA-Tauglichkeit; heute keine Empfehlung. |
| **Eigene RAL** (`ral-stm32h5`) | **Heute verwendet.** Aus dem SVD-File generiert (Register-Structs, Feld-Enums, Adressen im generierten `board/`), typsicher und MISRA-orientiert. Alle Treiber und das Board greifen darüber auf die Register zu. |

Vom Herstellercode bleibt nur CMSIS: Startup, `SystemInit`, `IRQn_Type` und der NVIC-Zugriff des Cortex-M33.

**Wichtig für MISRA:** Jeder Registerzugriff, egal ob über LL, CMSIS oder einen RAL, wandelt eine feste Adresse in einen Zeiger um (`reinterpret_cast` bzw. ein Cast im C-Stil in den CMSIS-Makros). Das ist eine unvermeidbare Deviation. Sie wird wie DEV-001 an einer Stelle gekapselt (Treiber bzw. PSAL) und als **DEV-002 (Memory-Mapped I/O)** dokumentiert. Der Herstellercode liegt in `extern/minerva-h533/third_party/st/` und wird von der Analyse ausgenommen.

## 8. Umsetzungsphasen

| # | Phase | Inhalt |
|---|---|---|
| 0 | **Vorlage** ✔ | CubeMX-Demo für Nucleo-H533RE in `stExample2`: Takt, Startup, Linker-Skript, TIM2, PendSV, Taster, LED, COM1 |
| 1 | **Gerüst** ✔ | CMake mit Presets `pc` und `nucleo` (Toolchain-Datei für `arm-none-eabi`, Cortex-M33), `config/`, leere PSAL-Schnittstelle, `src/psal/pc` mit `main` |
| 2 | **Dispatcher** ✔ | `extern/minerva/src/minerva/Dispatcher.h`, eine erste Treiber-Message, Tests |
| 3 | **App-Gerüst** ✔ | `ApplicationHighPrio`/`ApplicationLowPrio`, `sendRawMsg`, Verteilung nach Bereichen, `Application`, ein einfaches Modul pro Kontext; läuft auf dem PC |
| 4 | **Nucleo-Basis** ✔ (gebaut, auf dem Board noch nicht getestet) | `src/psal/h533`: `main`, 1-ms-Tick, `getTick`, `CriticalSection`, Assert-Hook, PendSV, `__WFI`; LED blinkt über einen Low-Prio-Timer |
| 5 | **Treiber** ✔ (gebaut, auf dem Board noch nicht getestet) | Taster (EXTI), LED, UART und Tick-Timer in `minerva-h533` (heute über die RAL), Callback per `Dispatcher::sendMsg` aus dem Interrupt |
| 6 | **Watchdog** (offen) | Lebenszeichen beider Kontexte |
| 7 | **Doku** | Readmes bereinigen, DEV-002, Config-Contract für `minerva`/`minerva-h533` |

## 9. Offene Punkte

- **Versionierung der Libraries:** umgesetzt, siehe [submodule-architecture.md](submodule-architecture.md), Abschnitt „Library Versions“. Offen ist nur, wann eine Version erhöht wird.
- **Drosseln von Treibern:** Schnittstelle in der PSAL-Fassade, z.B. `throttle()`.

## 10. Stand der Umsetzung

### Bauen

| Ziel | Befehle |
|---|---|
| PC: Simulation | in `projects/example1/example1_sim`: `cmake --preset Debug`, `cmake --build --preset Debug`; Ergebnis: `build/Debug/example1_sim` |
| PC: Unit-Tests | in `projects/example1/example1_tests`: `cmake --preset Debug`, `cmake --build --preset Debug`, `ctest --preset Debug` |
| Nucleo-H533RE | in `projects/example1/example1_h533`: `cmake --preset Debug` (oder `Release`), `cmake --build --preset Debug`; Ergebnis: `build/Debug/example1_h533.elf` und `.hex` |

Für die Nucleo-Presets wird `arm-none-eabi-gcc` ausschliesslich in der STM32CubeCLT gesucht (Umgebungsvariable `STM32CLT_PATH`, Version im Toolchain-File geprüft). Alle Builds laufen im Devcontainer (README.md).

Grösse: Release 5,9 KB Flash, 2,5 KB RAM (inkl. Stack und Heap laut Linker-Skript); Debug 11 KB Flash.

### Verhalten

- **LED** (PA5): blinkt mit 500 ms Umschaltintervall.
- **Taster** (PC13): Jeder entprellte Druck wechselt zwischen 500 ms und 100 ms. Die Entprellung macht das `ButtonModule` im High-Prio-Kontext mit einem 30-ms-Timer.
- **Konsole** (115200 8N1 über den virtuellen COM-Port des ST-LINK):
  - Beim Start erscheinen Begrüssung und Hilfe.
  - `f` = schnell, `s` = langsam, `g`/`b` = High-Prio-Text mit/ohne `HighPrioLock` (siehe 4.5), `?` = Hilfe.
  - Jede Änderung des Intervalls wird als `LED interval: … ms` gemeldet.
- **Messages:** sechs verschiedene POD-Typen.
  - Treiber: `InputChanged`, `SerialRx`
  - Applikation: `ButtonClicked`, `SetBlinkInterval`, `BlinkIntervalChanged`, `PrintHighPrioText`
  - Drei Wege überqueren die Kontextgrenze: Treiber (Interrupt) → Module, `ButtonModule` (High-Prio) → `LedModule` (Low-Prio) sowie `ConsoleModule` (Low-Prio) → `HighPrioTextModule` (High-Prio).
- **Kein `BipSignalBuffer`:** Der Header `config/SignalId.h` existiert trotzdem, weil gnd den Signal-Buffer immer mitbaut.

### Umsetzungsdetails

- **Weder HAL noch LL:** Takt, GPIO, EXTI, TIM2 und USART2 laufen über die RAL `ral-stm32h5` (`extern/minerva-h533/extern/ral-stm32h5`). Die Instanzen und ihre Adressen erzeugt der Task `board: example1` (`gen_board.py`) in `targets/h533/board/`; die Liste der Instanzen steht im Task in `gnd.code-workspace`.
- **Kein SysTick:** Der Update-Interrupt von TIM2 zählt jede Millisekunde den Tick hoch, weckt aus `__WFI()` und setzt PendSV; `getTick()` liest den Zähler.
- **Startcode:** Die Firmware wird mit `-nostartfiles` gelinkt; den Start übernimmt der `Reset_Handler` von ST. Ohne newlib-`crt0` entfallen stdio, `malloc` und die Syscall-Stubs. `targets/h533/psal/init_stubs.c` liefert die leeren `_init`/`_fini` für `__libc_init_array`.
- **Herstellercode:** kopiert nach `extern/minerva-h533/third_party/st/` (CMSIS, Apache-2.0, inkl. Startup und `system_stm32h5xx.c` unter `CMSIS/Device/ST/STM32H5xx/Source/Templates/`), mit Lizenzdateien. Das Linker-Skript liegt als Build-Konfiguration in `projects/example1/example1_h533/`. Die Header werden als System-Header eingebunden; die strengen Warnungen gelten nur für eigenen C++-Code.
- **Statische Objekte:** Treiber-Instanzen und Kompositionen haben Konstruktoren und liegen deshalb in funktionslokalen `static`-Objekten. Sie werden beim ersten Zugriff angelegt, also in `Board::init()` bzw. beim Anlegen der `Application` in `main()`, bevor die Interrupts freigegeben werden. Wegen `-fno-threadsafe-statics` darf der erste Zugriff nicht aus einem Interrupt kommen. Reine PODs (z.B. der Zustand von `CriticalSection` im PSAL) liegen dagegen direkt im anonymen Namespace: Sie werden schon vor `main()` initialisiert.
- **Volle Buffer** lösen in diesem Beispiel den Assert `AppAssertId::BufferFull` aus: Ein voller Buffer ist hier ein Dimensionierungsfehler. Eine echte Applikation kann an dieser Stelle zählen, melden oder Treiber drosseln. Wie knapp ein Buffer ist, zeigt `takePeak()` (höchster Füllstand seit dem letzten Aufruf, nach einem Überlauf `capacity() + 1`; danach beginnt eine neue Messung).
- **Assert auf dem Board:** sperrt die Interrupts und bleibt in einer Schleife stehen. Scope und Argument stehen für den Debugger in `g_assertInfo` (`PsalH533.cpp`).

### Beim ersten Test auf dem Board prüfen

- Startmeldung auf der Konsole (USART2, PA2/PA3) und Blinken der LED. Erst damit sind Takt, TIM2 und UART bestätigt.
- Taster: ein Klick pro Druck, auch bei Prellen. Polarität: Der USER-Taster des Nucleo ist aktiv high.
- Hängt die Firmware, mit dem Debugger in `core_assert_hook` bzw. `g_assertInfo` nachsehen.
