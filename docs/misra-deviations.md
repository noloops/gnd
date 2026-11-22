# MISRA-Deviations

Abweichungen von MISRA C++:2023 werden nach *MISRA Compliance:2020* dokumentiert. Jede Deviation hat:

- eine eindeutige ID (`DEV-nnn`), auf die der Code an der betroffenen Stelle verweist
- einen eng begrenzten Geltungsbereich
- eine Begründung, warum die regelkonforme Alternative schlechter ist
- die Risiken und die Massnahmen, die sie beherrschen
- einen Nachweis (Tests, Reviews)
- eine Genehmigung

Ziel ist, Abweichungen **selten, lokal und nachvollziehbar** zu halten. Eine Deviation ist keine Ausnahme für ein ganzes Projekt, sondern gilt für eine konkrete Stelle.

---

## Analyse-Umfang

MISRA C++:2023 gilt für den Code, der in die Firmware eingeht. Nur dort sind Abweichungen als Deviation zu dokumentieren.

**Analysiert** (eigener und generierter Produktcode):

- `extern/gnd/src/`, `extern/minerva/src/`
- `extern/minerva-h533/targets/h533/` (Treiber)
- `extern/minerva-h533/extern/ral-stm32h5/src/` und `.../extern/ral/src/` (RAL, generiert bzw. Infrastruktur)
- die Firmware der Beispiele, `projects/example1/` und `projects/example2/`: `config/`, `src/`, `targets/h533/psal/` (ausser `init_stubs.c`)
- deren `targets/h533/board/` (generiert von `gen_board.py`)

Generierter Code ist Produktcode und wird wie eigener Code analysiert.

**Nicht analysiert:**

| Was | Warum |
|---|---|
| `extern/minerva-h533/third_party/st/` (CMSIS: Header, Startup, `system_stm32h5xx.c`) | Herstellercode, als System-Header eingebunden |
| `projects/*/targets/h533/psal/init_stubs.c` | C, leere `_init`/`_fini` für `__libc_init_array` |
| Tests: `projects/*/tests/`, `projects/gnd_tests/`, `projects/minerva_tests/`, `.../ral-stm32h5/tests/` (u.a. `LayoutTest.cpp` mit `offsetof`), `.../extern/ral/tests/` (inkl. `compile_fail/`) | nicht Teil der Firmware |
| `projects/*/targets/sim/`, `projects/pc_basic/` | auf dem PC (Simulation, Beispiel), nicht Teil der Firmware |
| `tools/`, `extern/kojin/`, `.../extern/ralgen/` (Python) | Werkzeuge, kein C++ |

Die Tests dürfen deshalb Konstrukte verwenden, die MISRA im Produktcode verbietet, z.B. `offsetof` (Rule 21.2.4) in `LayoutTest.cpp`, ohne Deviation. Dafür muss die Analyse sie ausschliessen; das CMake-Target `ral_stm32h5_layout_test` ist eine eigene OBJECT-Library und geht nicht in die Firmware ein.

---

## DEV-001 – `std::memcpy` in `CopyBytes`

| Feld | Inhalt |
|---|---|
| **ID** | DEV-001 |
| **Regel** | *TODO: Regel-ID aus dem ersten Axivion-Lauf eintragen* (Verwendung von `std::memcpy` aus `<cstring>`, Konvertierung von Objektzeigern nach `void*`) |
| **Kategorie der Regel** | *TODO: Required / Advisory* (laut Regelwerk; Mandatory-Regeln dürfen nicht abweichen) |
| **Geltungsbereich** | ausschliesslich [extern/gnd/src/gnd/internal/CopyBytes.h](../extern/gnd/src/gnd/internal/CopyBytes.h), private statische Methode `gnd::internal::CopyBytes::copyBytes()`. Aufrufen dürfen nur die dort als `friend` eingetragenen Nutzer: `MessageBuffer` und `dispatch<TMsg>()`. Der Compiler weist jeden anderen Aufrufer ab; ein neuer Nutzer erfordert eine Änderung an `CopyBytes.h` und damit ein Review dieser Deviation. |
| **Zweck** | Kopieren von Messages in den und aus dem Byte-Speicher des `BipMsgBuffer` sowie in eine typisierte Stack-Instanz in `dispatch()` |
| **Begründung** | Die Objektrepräsentation eines POD lässt sich in C++17 nur auf zwei Arten byteweise kopieren: mit `std::memcpy` oder mit einem `reinterpret_cast` auf `unsigned char*`. `std::memcpy` ist die vom Standard ausdrücklich vorgesehene Variante für trivial kopierbare Typen und kommt ohne Cast aus. `std::bit_cast` gibt es erst ab C++20. |
| **Risiken** | 1. Falsche Grösse → Lesen oder Schreiben über Objektgrenzen<br>2. Überlappende Bereiche → undefiniertes Verhalten<br>3. Nicht trivial kopierbare Typen → undefiniertes Verhalten |
| **Massnahmen** | 1. Die Grösse stammt immer aus `sizeof(T)` des typisierten Objekts (in `makeRawMsg<T>()` bzw. `dispatch<T>()`) oder ist die konstante Header-Grösse. In `dispatch()` wird die gespeicherte Grösse zusätzlich per Assert gegen `sizeof(T)` geprüft (`gnd_dispatcher_assert`).<br>2. Quelle und Ziel liegen immer in verschiedenen Objekten (Stack ↔ Buffer-Speicher). Innerhalb des Buffers reserviert die BIP-Logik den Zielbereich exklusiv.<br>3. `static_assert(std::is_trivially_copyable_v<T>)` und `static_assert(std::is_standard_layout_v<T>)` in `makeRawMsg<T>()`, `dispatch<T>()` und für den internen Record-Header. |
| **Nachweis** | Geltungsbereich: durch den Compiler (Zugriffsschutz per `friend`). Korrektheit: Unit-Tests `MessageBufferTest.*` (u.a. 20 000 pseudo-zufällige Operationen gegen eine Referenz-Queue) und `DispatchTest.*` / `DispatchDeathTest.*` |
| **Code-Markierung** | Kommentar `// DEV-001` an der Aufrufstelle von `std::memcpy`. *TODO: Axivion-Suppression-Syntax ergänzen, sobald die Regel-ID bekannt ist.* |
| **Genehmigt von** | *Name, Funktion* |
| **Datum** | *JJJJ-MM-TT* |

---

## DEV-002 – Registerzugriffe (Memory-Mapped I/O)

| Feld | Inhalt |
|---|---|
| **ID** | DEV-002 |
| **Regel** | *TODO: aus dem ersten Axivion-Lauf bestätigen.* Voraussichtlich Rule 8.2.6 (Umwandlung einer Ganzzahl in einen Objektzeiger) für beide Stellen, bei den CMSIS-Makros zusätzlich Rule 8.2.2 (Cast im C-Stil) |
| **Kategorie der Regel** | *TODO: Required / Advisory* |
| **Geltungsbereich** | Genau zwei Stellen:<br>1. **Peripherie:** die generierten Funktionen in `projects/*/targets/h533/board/Board.cpp` (`board::gpioa()` usw., erzeugt von `gen_board.py` über die Tasks `board: exampleN`). Dort steht das einzige `reinterpret_cast` von einer Adresse auf ein Register-Struct der RAL.<br>2. **Core-Register:** das CMSIS-Makro `SCB` (`SCB->ICSR`, PendSV auslösen) in `projects/*/targets/h533/psal/Interrupts.cpp` und `main.cpp`. Die RAL deckt die Core-Peripherie des Cortex-M33 nicht ab.<br>Nicht betroffen sind die Treiber in `minerva-h533`: Sie erhalten nur Referenzen auf Register-Structs (`volatile stm32::gpio::Gpio&`) und kennen keine Adressen. Ebenso wenig `PsalH533.cpp`: Die Core-Intrinsics (`__get_BASEPRI()`, `__disable_irq()` usw.) greifen auf Spezialregister zu, nicht auf Adressen. Die Funktionen `NVIC_SetPriority()` und `NVIC_EnableIRQ()` sind Inline-Funktionen des Herstellercodes; die Umwandlung liegt dort (siehe Analyse-Umfang). |
| **Zweck** | Zugriff auf die Peripherie des Mikrocontrollers (FLASH, PWR, RCC, ICACHE, GPIO, EXTI, USART, I2C, TIM) und auf das SCB des Cortex-M33 |
| **Begründung** | Peripherie-Register liegen an festen Adressen. In C++ ist der Zugriff nur über einen Zeiger auf diese Adresse möglich. Eine Alternative ohne diese Umwandlung gibt es nicht. Die RAL sammelt sie in den generierten Funktionen von `board/Board.cpp`; CMSIS kapselt sie in Makros (`((SCB_Type *) SCB_BASE)`). |
| **Risiken** | 1. Falsche Adresse oder falsches Register<br>2. Falsches Feld oder falscher Wert in einem Register<br>3. Zugriff aus einem falschen Kontext (Rennen mit Interrupts)<br>4. Ausbreitung der Registerzugriffe in die Applikation |
| **Massnahmen** | 1. Keine Adressen und Register-Layouts von Hand: Die RAL generiert Register-Structs, Felder und die Gerätebeschreibung (`devices/stm32h533.json`) aus dem SVD-File von ST, `gen_board.py` die Adressen daraus. Jede generierte Datei enthält die SHA-256 ihrer Quelle; `--check` erkennt eine Änderung von Hand. Jedes Struct prüft seine Grösse (`static_assert(sizeof ...)`), `LayoutTest.cpp` den Offset jedes Registers. Die Core-Register kommen aus den CMSIS-Headern.<br>2. Felder sind typsicher: `ral::Bits<E>` nimmt nur die Felder seines Registers an; Werte, die nicht in ein Feld passen, und Indizes ausserhalb eines Feld-Arrays sind ein Fehler beim Übersetzen bzw. ein Assert (`ral::ral_assert_failed()` → `RalScope`).<br>3. Jede Peripherie gehört genau einem Treiber-Objekt; Zugriffe aus Interrupts beschränken sich auf das Quittieren und das Versenden einer Message.<br>4. Die Applikation sieht nur statische Fassaden (`src/psal`) mit `friend`-Zugriff. `board/Board.h` liegt unter `targets/h533/` und ist nur für `${PROJECT_PLATFORM}` sichtbar. |
| **Nachweis** | Generator: Unit-Tests von `ralgen` (`extern/ralgen/tests/`). RAL: Unit-Tests und Compile-Fail-Tests (`extern/ral/tests/`), `LayoutTest.cpp`. Treiber: Review der Disassembly gegen RM0481 Rev 5 (Offsets und Werte) beim Umstellen auf die RAL. Geltungsbereich: Include-Struktur (Adressen nur in `board/Board.cpp`, `SCB` nur in den genannten Dateien) und Review. Korrektheit: Test auf dem Nucleo-H533RE (siehe `docs/EXAMPLE1.md`, Abschnitt 10, und `docs/EXAMPLE2.md`). |
| **Code-Markierung** | `board/Board.cpp`: Kommentar „The only casts from an address to a pointer (MISRA deviation for register access)“ vom Generator (die RAL ist projektunabhängig und kennt die ID nicht). `Interrupts.cpp`, `main.cpp`: Kommentar `DEV-002` am Kopf der Datei. *TODO: Axivion-Suppression-Syntax ergänzen.* |
| **Genehmigt von** | *Name, Funktion* |
| **Datum** | *JJJJ-MM-TT* |

---

## Vorlage für weitere Deviations

```markdown
## DEV-nnn – <Kurztitel>

| Feld | Inhalt |
|---|---|
| **ID** | DEV-nnn |
| **Regel** | <Regel-ID und Kurztext> |
| **Kategorie der Regel** | Required / Advisory |
| **Geltungsbereich** | <Datei(en), Funktion(en) – so eng wie möglich> |
| **Zweck** | <was der Code tun muss> |
| **Begründung** | <warum die regelkonforme Lösung schlechter ist> |
| **Risiken** | <was schiefgehen kann> |
| **Massnahmen** | <wie die Risiken beherrscht werden> |
| **Nachweis** | <Tests, Reviews> |
| **Code-Markierung** | `// DEV-nnn` + Tool-Suppression |
| **Genehmigt von** | <Name, Funktion> |
| **Datum** | <JJJJ-MM-TT> |
```
