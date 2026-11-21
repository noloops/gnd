# example2 – Sensoren über I2C mit Signalen und Bus-Reservation

## 1. Ziel

example2 baut auf example1 auf und zeigt zwei neue Konzepte an einem realistischen Fall, den Sensoren des
X-NUCLEO-IKS4A1 auf dem NUCLEO-H533RE:

- **Signale:** Ereignisse ohne Nutzdaten (`SignalBuffer`), die vor Messages verarbeitet werden
- **Bus-Reservation:** Ein Modul reserviert den I2C-Bus über eine PSAL-Klasse exklusiv für eine Folge von Transfers.

Vier Sensoren teilen sich den Bus, jeder in einem eigenen Modul: STTS22H (Temperatur), LPS22DF (Druck und
Temperatur) und LSM6DSV16X (Beschleunigung und Drehrate) mit Registern, SHT40 (Feuchte und Temperatur) mit
Kommandos. Beim Start fordern alle gleichzeitig den Bus an; die anderen warten, bis der erste ihn freigibt.

Referenz für die Hardware: `IKS4A1Example` (ST DataLogTerminal mit Polling, auf dem Board getestet).

## 2. Entschiedene Punkte

| Thema | Entscheidung |
|---|---|
| Eigenes Beispiel | example1 bleibt der Einstieg (Messages, Timer, zwei Kontexte). example2 dupliziert bewusst Gerüst, PSAL-Targets und CMake, damit jedes Beispiel für sich lesbar bleibt. |
| Kontexte | Sensor-Module laufen High-Prio, die Konsole Low-Prio. Nur der High-Prio-Kontext hat einen `SignalBuffer`. |
| PSAL | Namespace und Ordner heissen `psal` (produktspezifisch), wie in example1. |
| Signale | `Dispatcher::sendSignal(receiver, signal)`, Empfänger zur Laufzeit (z.B. der aktuelle Bus-Owner), keine Compile-Zeit-Prüfung. Jedes Modul, das Signale empfängt, hat `handleSignal(config::SignalId)` mit `switch` und Assert im `default`. Module ohne Signale haben keinen Handler. |
| Signal-Semantik | Ein Signal heisst „schau nach“, nicht „genau ein Ereignis“: Bei `I2c1Ready` prüft das Modul `isOwner()`, bei `I2c1Done` `!isBusy()`. Signale, die nicht zum eigenen Zustand passen, werden ignoriert. |
| Priorität | Vor jeder Message und jedem Timeout werden alle anstehenden Signale verarbeitet. Ein Signal kann eine früher gesendete Message überholen. |
| Reservation | `request()` → immer `I2c1Ready` (auch bei freiem Bus, ein Codepfad im Modul) → Transfers → `release()` auf jedem Pfad, auch nach Fehlern. Warteschlange FIFO mit `UniqueEnumQueue`, jedes Modul höchstens einmal. |
| Bus und PSAL | `psal::I2c1` enthält nur das Plattformspezifische (`startTransfer`, `isBusy`, `result`); einziger `friend` ist `app::SharedBus`. Reservation und Prüfungen liegen in `SharedBus` (Applikation, Template mit dem Plattform-Bus als Parameter, testbar mit einem Fake-Bus). Die Instanz `I2c1Bus` lebt in `ApplicationHighPrio`, die Sensor-Module bekommen eine Referenz im Konstruktor (bei der Aggregatinitialisierung des generierten Structs `kojin::HighPrioModules`). Wer den Bus nutzt, entscheidet damit die Komposition; nur Module des High-Prio-Kontexts kommen an die Referenz. |
| Kein Abbruch | Es gibt kein `abort()`. Dafür endet jeder Transfer garantiert mit `I2c1Done`, auch bei NACK, Bus-Fehler und hängendem Bus (Clock-Timeout der Hardware). |
| Sensor-Zugriff | Keine ST-Treiber. Register und Werte stehen als `constexpr` im Modul (Bitfelder als `0b`-Literal mit `'`), Konfiguration und Auslesen ebenfalls. |
| Konfiguration | Läuft asynchron in derselben Reservation wie die erste Messung. Nach einem Fehler und beim Einschalten wird neu konfiguriert (`isConfigured()`). |
| Messintervall | Pro Sensor-Modul ein Timer, 50 … 1000 ms, ein-/ausschaltbar über Messages von der Konsole. Läuft eine Sequenz noch (Bus belegt), fällt die Messung aus. |
| Basisklasse | Eine Basisklasse `SensorModule` für alle Sensoren (siehe Abschnitt 4). Das Kind implementiert nur zwei Hooks (`handleInit`, `handleRead`) als kleine Zustandsmaschinen mit lokalen Zuständen; Pausen, Fehler und Reservation regelt die Basis. |

## 3. Ordnerstruktur

Wie example1 (siehe EXAMPLE1.md, Abschnitt 3):

```
projects/example2/
    config/                     # SignalId (I2c1Ready, I2c1Done), ScopeId, Messages; ModuleId und TypeIds generiert
    src/psal/                   # PSAL-Schnittstelle: I2c1.h (nur startTransfer/isBusy/result), SerialPort.h
    src/app/bus/
        SharedBus.h             # Reservation (Owner + Warteschlange, Ready-Signal) und Prüfungen vor einem Transfer
        I2c1Bus.h               # using I2c1Bus = SharedBus<I2c1Ready, psal::I2c1, Benutzer …>
    src/app/modules/            # SensorModule (Basis), Stts22hModule, Lps22dfModule, Sht40Module, Lsm6dsv16xModule
                                # (High-Prio), ConsoleModule (Low-Prio); je Modul eine <Modul>.def.txt
    kojin.def.txt               # Eingabe für kojin, bindet die <Modul>.def.txt ein ($Include)
    targets/h533/psal/          # Board (I2C1 an PB6/PB7), Interrupts, PsalH533 (startTransfer, isBusy, result)
    targets/sim/psal/           # simulierte Sensoren (Registermodell) hinter psal::I2c1
    tests/                      # Modul-Tests mit echtem I2c1Bus auf gemocktem psal::I2c1, SharedBus-Tests
```

Neu in den Bibliotheken:

- `gnd`: `dispatch(SignalElement, handler)` ruft `handler.handleSignal(signal)` auf.
- `minerva` (Bibliothek der Produktfamilie): `Dispatcher::sendSignal()`, von der
  Applikation definiert wie `sendRawMsg()`, und `UniqueEnumQueue` (FIFO, jeder Enum-Wert höchstens einmal; die
  Warteschlange von `SharedBus`), getestet in `projects/minerva_tests`.
- `minerva-h533`: `I2cMaster`, interruptgesteuert, sendet am Ende jedes Transfers ein Signal an den Empfänger.

## 4. Sensor-Module: Basisklasse und Hooks

Alle Sensor-Module erben von `SensorModule`. Die Basis übernimmt Ein/Aus, Intervall, Mess-Timer, Reservation des
Busses, Signalprüfung, Pausen und die Fehlerbehandlung. Das Kind implementiert zwei Hooks:

```cpp
messages::SensorFault handleInit(std::uint16_t& state, Tick& delayMs);  // identifizieren, konfigurieren
messages::SensorFault handleRead(std::uint16_t& state, Tick& delayMs);  // eine Messung inkl. Meldung der Werte
```

**Regeln:**

- Ein Hook ist eine kleine Zustandsmaschine mit **lokalen** Zuständen (`constexpr` in der Methode). Gemeinsam ist nur
  `kStateIdle` (protected in der Basis): Die Basis ruft den Hook mit `kStateIdle` auf, um die Phase zu starten; schreibt
  der Hook `kStateIdle` zurück, ist die Phase fertig.
- Vor jedem Aufruf setzt die Basis `delayMs` auf 0. Pro Aufruf darf der Hook
  - **höchstens einen Transfer** starten (`writeRead()`, `write()`, `read()` der Basis, die die eigene `ModuleId`
    einsetzen): Die Basis wartet auf `I2c1Done` und ruft den Hook mit dem neuen Zustand wieder auf. Bei einem
    Bus-Fehler meldet sie den Fehler, ohne den Hook aufzurufen.
  - eine **Pause** verlangen (`delayMs > 0`, nach dem Transfer, falls es einen gibt): Die Basis gibt den Bus frei,
    wartet und fordert ihn danach neu an. Während einer Pause ist der Bus immer frei.
  - einen **Fehler** zurückgeben: Die Basis setzt den Zustand zurück, gibt den Bus frei, meldet `SensorFailed` und
    initialisiert beim nächsten Intervall neu. Das ist fest eingebaut.
- `handleInit()` läuft vor der ersten Messung, nach dem Einschalten und nach jedem Fehler; danach folgt
  `handleRead()` in derselben Reservation.
- Falsche Benutzung löst `AppAssertId::SensorHookMisuse` aus: unbekannter Zustand, zweiter Transfer in einem Aufruf,
  Fehler zusammen mit einem Transfer (er wird erst mit dem nächsten Zustand gemeldet, wenn die Daten da sind), Pause
  mit `kStateIdle`.

**Die drei Sensoren:**

| | `handleInit` | `handleRead` |
|---|---|---|
| STTS22H, LPS22DF | Idle: WHOAMI lesen → CheckId: prüfen (`WrongId`), CTRL schreiben, Idle | Idle: Daten lesen → Report: umrechnen, melden, Idle |
| LSM6DSV16X | Idle: WHO_AM_I lesen → CheckId: prüfen, CTRL6 (±1000 dps) → WriteCtrl8: CTRL8 (±4 g) → WriteCtrl1To3: CTRL1 .. CTRL3 (60 Hz, BDU), Idle | Idle: 12 Bytes ab OUTX_L_G lesen → Report: umrechnen, melden, Idle |
| SHT40 | Idle: Kommando 0x89, Pause 10 ms → ReadSerialNumber: 6 Bytes lesen → CheckSerialNumber: CRC prüfen, Idle | Idle: Kommando 0xFD, Pause 10 ms → ReadAnswer: 6 Bytes lesen → Report: CRC prüfen, melden, Idle |

Der SHT40 hat keine Register: Kommando schreiben, warten, 6 Bytes lesen (zwei 16-Bit-Werte mit je einer CRC-8).
Während der Wartezeit ist der Bus für die anderen Sensoren frei; ein Kommando braucht so zwei Reservationen. Statt
WHOAMI identifiziert ihn eine Seriennummer mit richtiger CRC. Ein falscher CRC meldet `SensorFault::Crc`.

**Ablauf auf dem Bus** (STTS22H, nicht konfiguriert):

```
SensorModule (Timer)        I2c1Bus (SharedBus)              psal::I2c1 -> I2cMaster (ISR)
    request(id)        ->   in die Warteschlange; Bus frei:
                            Owner = id, sendSignal(I2c1Ready)
    I2c1Ready, isOwner -> handleInit(Idle): writeRead(WHOAMI)
                       ->   prüft Owner und !isBusy()   ->   startTransfer, am Ende sendSignal(I2c1Done)
    I2c1Done, !isBusy, result() == Ok -> handleInit(CheckId): write(CTRL), Idle
    I2c1Done ...       -> handleRead(Idle): writeRead(TEMP)
    I2c1Done ...       -> handleRead(Report): TemperatureMeasured an ConsoleModule, Idle
    release(id)        ->   nächstes Modul in der Warteschlange: sendSignal(I2c1Ready)
```

**Asserts in `SharedBus`** (`AppScope`): `request()` von einem Modul ausserhalb der Benutzerliste oder vom aktuellen
Owner, Transfer oder `release()` ohne Owner zu sein, Transfer oder `release()` während eines laufenden Transfers.

**Kein Lock:** `SharedBus` wird nur aus dem High-Prio-Kontext benutzt, wie der `TimeoutManager`. Den Zustand des
laufenden Transfers (`isBusy()`, `result()`) liest er beim Treiber.

**Puffergrösse:** Pro Bus läuft höchstens ein Transfer, und jedes Modul wartet höchstens einmal. Pro Bus und Modul
steht also höchstens ein Signal an; 8 Elemente im `SignalBuffer` reichen.

## 5. I2C-Treiber (`minerva::drv::I2cMaster`)

- Registerzugriff über die RAL `ral-stm32h5` (wie alle Treiber). `init()` erhält die Felder von TIMINGR als
  `I2cMaster::Timing`, nicht den Rohwert aus CubeMX.
- Ein Transfer: `txLength` Bytes schreiben, dann nach Repeated Start `rxLength` Bytes lesen; je höchstens 255 (kein
  Reload-Modus).
- Abschluss über einen einzigen Pfad: STOPF. Nach einem NACK sendet die Hardware den STOP selbst.
- Fehler-Interrupt (BERR, ARLO, TIMEOUT): Software-Reset des Peripherieblocks (PE = 0 / 1), dann Abschluss.
- Clock-Timeout: SCL länger als 25 ms low gilt als Fehler (`TIMEOUTR`, TIMEOUTA = 390 bei 32 MHz).
- Timing `0x00300F38` (400 kHz bei 32 MHz Kernel-Takt) aus dem CubeMX-Projekt der Referenz.

## 6. Bedienung

**Konsole** (USART2 über ST-LINK VCP, 115200 8N1, Zeilen mit Enter abschliessen, Echo durch das Board):

Der erste Buchstabe wählt den Sensor: `t` = STTS22H, `p` = LPS22DF, `h` = SHT40, `m` = LSM6DSV16X.

| Eingabe | Wirkung |
|---|---|
| `t+`, `p+`, `h+`, `m+` | Messung ein (konfiguriert neu) |
| `t-`, `p-`, `h-`, `m-` | Messung aus |
| `t250` usw. | Messintervall 250 ms (das Modul begrenzt auf 50 … 1000 ms) |
| `b` | Höchster Füllstand der drei Buffer seit dem letzten `b`, als Peak/Kapazität, z.B. `b: high msg 48/256, high sig 3/8, low msg 120/512` (High-Prio-Messages, High-Prio-Signale, Low-Prio-Messages). Messages in Bytes inkl. Header, Signale in Stück; entscheidend ist das Verhältnis. Nach einem Überlauf steht Kapazität + 1. |
| `?` | Hilfe |

`b` holt die Werte über das Interface `app::BufferUsageSource` (`src/app/modules/BufferUsageSource.h`), das `Application` implementiert: `ConsoleModule` kennt so weder die Applikation noch die Buffer. Jeder Buffer liest und setzt seinen Peak mit `takePeak()` unter einer Sperre zurück, damit kein `push()` dazwischen verloren geht.

Startwerte: STTS22H und LSM6DSV16X alle 500 ms, LPS22DF und SHT40 alle 1000 ms. Jede Antwort beginnt mit dem
Buchstaben des Sensors, also demselben wie im Befehl. Einstellungen und Fehler nennen zusätzlich den Sensor:

```
t: T = 23.45 C
p: T = 23.41 C, p = 967.12 hPa
h: T = 23.38 C, RH = 45.20 %
m: a = -7 31 1005 mg, g = 35 140 280 mdps
m: LSM6DSV16X, off, 300 ms
h: SHT40, error: crc error
```

Beim LSM6DSV16X stehen Beschleunigung (mg) und Drehrate (mdps) jeweils für X, Y, Z. Liegt das Board flach, zeigt Z
etwa 1000 mg (Erdbeschleunigung); beim Kippen wandert sie auf X oder Y.

Mehrere Werte eines Sensors stehen auf einer Zeile: Sie stammen aus derselben Messung.

**Simulation** (`sim/`): Tasten gehen wie bei einem Terminal an die Konsole. **F1** … **F4** trennt den simulierten
STTS22H / LPS22DF / SHT40 / LSM6DSV16X bzw. verbindet ihn wieder (dann NACK und neue Konfiguration), **Esc** beendet.
Die Register-Sensoren sind als Registermodell simuliert, der SHT40 als Kommandomodell; er antwortet erst 9 ms nach
dem Kommando (vorher NACK, wie das echte Bauteil). Die Werte pendeln langsam (22 … 24 °C, 967 … 972 hPa, 40 … 50 %);
der simulierte LSM6DSV16X kippt alle 8 s um die Y-Achse hin und her.

## 7. Auf dem Board noch zu prüfen

Der STTS22H allein ist auf dem Board getestet. Für LPS22DF, SHT40, LSM6DSV16X und den gemeinsamen Betrieb:

1. Werte plausibel (Vergleich mit dem DataLogTerminal der Referenz: Druck ≈ 967 hPa bei ~400 m ü. M., die drei
   Temperaturen auf ~0,1 °C gleich, Feuchte im Bereich der Referenz, LSM6DSV16X flach: Z ≈ 1000 mg, X/Y ≈ 0, Gyro
   wenige 100 mdps Offset).
2. Intervall 50 ms und 1000 ms, Ein/Aus.
3. NACK: Adresse im Modul testweise ändern → `t: STTS22H, error: no answer`, danach wieder Messwerte.
4. Clock-Timeout: SCL (D15) kurz gegen GND ziehen → Fehler statt Hänger. Laut Referenzhandbuch ist TIMEOUT ein
   SMBus-Merkmal; zu prüfen, ob es bei I2C1 im I2C-Modus greift.
5. Logic Analyzer an PB6/PB7: `START 0x70 0x06 RESTART 0x71 TL TH STOP` beim Auslesen des STTS22H,
   `START 0xBA 0x28 RESTART 0xBB XL L H TL TH STOP` beim LPS22DF, beim SHT40 `START 0x88 0xFD STOP`, ~10 ms
   später `START 0x89 TM TL CRC HM HL CRC STOP`, beim LSM6DSV16X `START 0xD6 0x22 RESTART 0xD7` + 12 Bytes + `STOP`.
6. Alle Sensoren auf 50 ms: Die Transfers laufen abwechselnd, nie gleichzeitig; in der Wartezeit des SHT40 laufen
   die Transfers der anderen (Logic Analyzer).
