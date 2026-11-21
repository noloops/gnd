# PSAL-Mocks für Unit-Tests (London Style)

Wie man Module testet, die PSAL-Fassaden aufrufen, und dabei Reihenfolge, Argumente und Rückgabewerte der
PSAL-Aufrufe mit gmock prüft. Der Mechanismus liegt in `extern/gnd/tests/support/MockRegistry.h/.cpp`.

## 1. Prinzip: Austausch zur Link-Zeit

Eine PSAL-Fassade ist eine statische Klasse mit privaten Methoden; Zugriff haben nur die `friend`-Module. Die
Implementierung liegt im Plattform-PSAL (`targets/<plattform>/psal`). Ein Testprogramm linkt statt dieser
Implementierung eine **Test-Implementierung**, die jeden Aufruf an einen Mock weiterleitet.

- Der Produktivcode bleibt unverändert: keine virtuellen Schnittstellen, keine Injektion nur für Tests. Das ist
  dasselbe Prinzip wie bei `CriticalSection`, `getTick()` und `Dispatcher::sendRawMsg()`.
- Die Wahl gilt **pro PSAL-Klasse**: In einem Testprogramm kann `MainDrive` gemockt (London) und `I2c1` ein Fake mit
  Zustand (Detroit) sein. Nur dieselbe Klasse kann in einem Programm nicht beides sein. Soll ein Mock sich
  standardmäßig wie ein Fake verhalten, reicht `ON_CALL(...).WillByDefault(Invoke(...))` von gmock.

## 2. Bausteine

| Name | Aufgabe |
|---|---|
| `testsupport::MockRegistry` | Register aller Mocks; `resetAll()` zerstört alle, gmock prüft dabei ihre Erwartungen |
| `testsupport::MockSlot<TMock>` | Platz für einen Mock, beim ersten Zugriff (`get()`) erzeugt |
| `testsupport::StrictFunctionMock<Signatur>` | strenger Mock einer Methode: jeder Aufruf muss erwartet sein |
| `testsupport::NiceFunctionMock<Signatur>` | nachsichtiger Mock: Aufrufe ohne Erwartung sind erlaubt |

**Streng oder nachsichtig** wählt man pro Methode: streng für Aufrufe, auf die es ankommt (Aktoren, z.B. ein
Antrieb), nachsichtig für Aufrufe, die die meisten Tests nicht interessieren (z.B. Trace-Ausgabe). Sonst muss jeder
Test jede Trace-Zeile erwarten, und ein geänderter Text bricht viele Tests, obwohl sich das Verhalten nicht ändert.
Ein Test, der den Trace prüfen will, setzt trotzdem eine Erwartung.

## 3. Pro PSAL-Klasse im Produkt

Eine Mock-Struktur mit einem Mock pro Methode und eine Test-Implementierung, die weiterleitet. Beides gehört zu den
Tests des Produkts, weil es dessen PSAL abbildet.

```cpp
// tests/mock/MainDriveMock.h
struct MainDriveMock final {
	static inline testsupport::StrictFunctionMock<bool(std::uint16_t, std::uint16_t)> init {};
	static inline testsupport::StrictFunctionMock<bool(std::int32_t, std::uint16_t)> moveToPosition {};
	static inline testsupport::StrictFunctionMock<MainDrive::Status()> getStatus {};
};

// tests/support/MainDrive.cpp - ersetzt targets/<plattform>/psal/MainDrive.cpp im Testprogramm
bool MainDrive::moveToPosition(std::int32_t const targetPosition, std::uint16_t const maxSpeed) noexcept {
	return MainDriveMock::moveToPosition.get().Call(targetPosition, maxSpeed);
}
```

Das Muster ist mechanisch und ließe sich später aus den PSAL-Headern generieren.

## 4. Ein Test

```cpp
TEST(PipetteXAxisModule, moveToHomeReachesZero) {
	testsupport::MockRegistry::resetAll();
	::testing::InSequence const sequence {};
	EXPECT_CALL(psal::MainDriveMock::init.get(), Call(100U, 100U)).WillOnce(Return(true));
	EXPECT_CALL(psal::MainDriveMock::moveToPosition.get(), Call(0, 200U)).WillOnce(Return(true));
	EXPECT_CALL(psal::MainDriveMock::getStatus.get(), Call()).WillOnce(Return(psal::MainDrive::Status {true, 0}));
	app::PipetteXAxisModule xAxis {};

	EXPECT_TRUE(xAxis.moveToHome());

	testsupport::MockRegistry::resetAll();
}
```

**`resetAll()` steht bewusst explizit am Anfang und am Ende jedes Tests**, nicht versteckt in einer Fixture: Man sieht
beim Lesen und Debuggen, wo die Mocks entstehen und wo gmock prüft. Vergisst ein Test den Aufruf am Ende, gehen seine
offenen Erwartungen nicht verloren; sie werden beim `resetAll()` des nächsten Tests gemeldet, dann allerdings unter
dessen Namen.

## 5. Warum kein Multi-Threading-Check nötig ist

Die Mocks sind statische Objekte ohne Sperre. Gleichzeitige Zugriffe aus mehreren Threads wären ein Fehler; trotzdem
prüft `MockRegistry` das nicht:

- **gtest führt die Tests eines Programms nacheinander in einem Thread aus.** Es gibt keinen parallelen Testmodus in
  Threads.
- **`gtest_discover_tests` startet jeden Test als eigenen Prozess** (ctest, auch parallel mit `ctest -j`). Prozesse
  teilen keine statischen Objekte.
- **Death-Tests** laufen in einem eigenen Prozess.
- **Auf dem PC gibt es keine echten Interrupts:** Module rufen die PSAL synchron aus dem Testcode auf; Treiber-Callbacks
  werden im Test von Hand ausgelöst, ebenfalls im Test-Thread.

Nur ein Test, der selbst Threads startet, könnte Mocks gleichzeitig benutzen; das liegt in seiner Verantwortung (so
steht es im Header). Ein Check hätte zudem aus einer `noexcept`-Fassade werfen müssen, was in `std::terminate` endet.

## 6. Mock oder Fake?

| PSAL-Art | Besser geeignet | Beispiel |
|---|---|---|
| synchron: Anfrage, Antwort, Reihenfolge wichtig | Mock (dieses Dokument) | Antrieb: `init`, `moveToPosition`, `getStatus` |
| asynchron oder mit Zustand: Aufruf jetzt, Abschluss später | Fake mit Zustand | `psal::I2c1` in example2 (`TestPsal.cpp`: Transfer aufzeichnen, später mit `completeTransfer()` beenden) |
| Ausgabe, deren Inhalt geprüft wird | Fake, der aufzeichnet | `SerialPort` (Text sammeln und vergleichen), `Led::toggle()` (zählen) |

Die PSALs von example1 und example2 sind alle von der Fake-Art; dort werden deshalb (noch) keine Mocks verwendet.
Das Muster zeigt `extern/gnd/tests/MockRegistryTest.cpp` mit einer kleinen Ersatz-PSAL (ein Antrieb mit
strengem, eine Trace-Ausgabe mit nachsichtigem Mock); der Test prüft zugleich, dass `resetAll()` fehlende und der
strenge Mock unerwartete Aufrufe meldet.

## 7. Einbinden (CMake)

```cmake
set(GND_TESTS ${CMAKE_CURRENT_SOURCE_DIR}/../../../extern/gnd/tests)
target_include_directories(${PROJECT_COMMON} PRIVATE ${GND_TESTS})
target_sources(${PROJECT_COMMON} PRIVATE ${GND_TESTS}/support/MockRegistry.cpp)
target_link_libraries(${PROJECT_COMMON} PRIVATE GTest::gmock GTest::gtest_main)
```

gmock wird in `cmake/GoogleTest.cmake` mitgebaut (`BUILD_GMOCK ON`); `projects/gnd_tests` zeigt die Einbindung.
