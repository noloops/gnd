# Receiver-Prüfung zur Compile-Zeit

Status: umgesetzt (gnd, minerva, minerva-h533, example1, pc_basic, gnd_tests). Die gnd-Tests sind ein eigenes Projekt (`projects/gnd_tests`) mit den Test-Modulen `testmodule::ModuleA`/`ModuleB` (`extern/gnd/tests/TestModules.h`). Sie verwenden den Generator nicht: `config/TypeIds.h` mit `Accepts` ist von Hand geschrieben, und `DispatchTest.cpp` hat einen eigenen kleinen `switch` statt eines generierten `handleRawMsg()`. Offen: Review-Regeln in eine Review-Checkliste aufnehmen.

## Problem

Eine Message wurde mit fest codiertem Receiver als Laufzeitwert verschickt:

```cpp
minerva::Dispatcher::sendMsg(config::ModuleId::LedModule, messages::ButtonClicked {0U});
```

Unterstützt das Modul den Message-Typ nicht, fällt das erst zur Laufzeit auf: im `default`-Zweig des generierten `handleRawMsg()` (`kojin_assert(false, KojinAssertId::UnexpectedMessage)`), und nur, wenn dieser Pfad tatsächlich durchlaufen wird.

Werkzeuge der statischen Code-Analyse finden diesen Fehler nicht zuverlässig. Der Weg vom `sendMsg()` zum `default`-Zweig führt über den Message-Buffer: Typ und Receiver werden zu Zahlen in einem Byte-Speicher, der von mehreren Kontexten beschrieben und in einem anderen Kontext gelesen wird. Dort verliert jede Wertverfolgung den Bezug zum ursprünglichen Aufruf. Im besten Fall entsteht eine allgemeine Warnung zu jedem `default`-Zweig, ohne Hinweis auf den fehlerhaften Sendeaufruf.

## Lösung: generierter Type-Trait

Die Information, welches Modul welche Messages annimmt, steht bereits in den Moduldefinitionen (`*.def.txt`). Der Generator kojin erzeugt daraus schon `config/TypeIds.h` und die `switch`-Anweisungen in `MsgDispatch.cpp`. Aus derselben Quelle erzeugt er zusätzlich einen Type-Trait:

```cpp
// generated, in config/TypeIds.h
namespace config {
	template <ModuleId kReceiver, typename TMsg>
	struct Accepts final : std::false_type {};

	template <>
	struct Accepts<ModuleId::ButtonModule, minerva::InputChanged> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ConsoleModule, minerva::SerialRx> final : std::true_type {};
	...
} // namespace config
```

`Accepts` liegt in `config/`, nicht in `app/`: gnd, minerva und die Treiber-Bibliotheken binden Header aus `config/` ohnehin ein (Config-Contract), dürfen aber nicht von `app/` abhängen. Die Message-Typen sind in `config/TypeIds.h` bereits vorwärts deklariert, mehr braucht der Trait nicht.

Geprüft wird an der einzigen Stelle, an der eine Message zur `RawMsg` wird: in `gnd::makeRawMsg()`. Der Receiver ist dort ein Template-Parameter:

```cpp
// gnd: RawMsg.h
template <config::ModuleId kReceiver, typename TMsg>
inline RawMsg makeRawMsg(TMsg const& msg) noexcept {
	...
	static_assert(config::Accepts<kReceiver, TMsg>::value, "receiver does not handle this message type");
	return RawMsg {kReceiver, TypeIdOf<TMsg>::kValue, static_cast<std::uint16_t>(sizeof(TMsg)), &msg};
}

// minerva: Dispatcher.h
template <config::ModuleId kReceiver, typename TMsg>
static inline void sendMsg(TMsg const& msg) noexcept {
	sendRawMsg(gnd::makeRawMsg<kReceiver>(msg));
}
```

```cpp
Dispatcher::sendMsg<config::ModuleId::LedModule>(messages::ButtonClicked {0U});   // ok
Dispatcher::sendMsg<config::ModuleId::LedModule>(minerva::SerialRx {65U}); // Compile-Fehler
Dispatcher::sendMsg<config::ModuleId::None>(messages::ButtonClicked {0U});        // Compile-Fehler
```

Eine Variante mit Receiver als Laufzeitwert gibt es nicht mehr, weder in `makeRawMsg()` noch in `Dispatcher::sendMsg()`.

Eigenschaften:

- **Vollständig:** Jeder Sendeaufruf wird geprüft, nicht nur die von Tests erreichten.
- **Nicht umgehbar:** Ausser dem Buffer (`peek()`) erzeugt nur `makeRawMsg()` eine `RawMsg`, und dort ist der Receiver immer ein Template-Parameter. Nur wer das Aggregat `RawMsg` direkt füllt, umgeht die Prüfung (bewusst in `testpsal::deliverUnsafe()`).
- **Keine Fehlalarme:** Die Prüfung ist exakt, sie verwendet dieselbe Quelle wie der Dispatch.
- **Ohne Laufzeitkosten:** `Accepts` und `static_assert` existieren nur zur Compile-Zeit.
- **Konsistent per Konstruktion:** `Accepts` und `handleRawMsg()` werden aus denselben Moduldefinitionen generiert und können nicht auseinanderlaufen.
- **Config-Contract:** `config/TypeIds.h` mit `Accepts` ist Pflicht für jede Applikation, die `RawMsg.h` verwendet (pc_basic: von Hand gepflegt).

## Namenskonvention statt ID-Zuordnung

Der Trait braucht für jedes Modul die passende `ModuleId`. Die Moduldefinitionen nennen aber Klassen (`app::LedModule`), keine IDs. Eine feste Konvention macht eine zusätzliche Zuordnung überflüssig:

> Der Klassenname eines Moduls ist gleich dem Literal in `config::ModuleId`.
> `app::LedModule` ↔ `config::ModuleId::LedModule`

Der Generator bildet aus dem Klassennamen ohne Namespace direkt das Enum-Literal. Er muss die IDs (Zahlenwerte, Bereiche, Kontexte) nicht kennen und `config/ModuleId.h` nicht lesen.

Die Konvention prüft sich selbst: Fehlt das Literal oder ist es anders geschrieben, kompiliert der generierte Code nicht. In example1 ist sie erfüllt (`ButtonModule`, `ConsoleModule`, `LedModule`).

## Treiber

Ein Treiber besteht aus zwei Klassen:

- **`ExtiInput`:** der eigentliche Treiber, ohne Template und ohne `ModuleId`. Er sendet über eine pure virtual Methode `sendMsg()`, eine pro Message-Typ.
- **`ExtiInputFor<kReceiver>`:** eine dünne Ableitung, die nur `sendMsg()` implementiert und dabei den Receiver festlegt. Hier findet die Prüfung statt, über `Dispatcher::sendMsg<kReceiver>()`.

```cpp
// minerva-h533: ExtiInput.h
class ExtiInput {
public:
	struct Config final { ... };

	explicit ExtiInput(Config const& config) noexcept : m_config {config} {}

	void init() noexcept;
	void onInterrupt() noexcept; ///< calls sendMsg(minerva::InputChanged {...})
	...

protected:
	~ExtiInput() = default;

	virtual void sendMsg(minerva::InputChanged const& msg) noexcept = 0;

private:
	Config const m_config;
};

/// ExtiInput that sends to kReceiver; checks at compile time that kReceiver handles the messages.
template <config::ModuleId kReceiver>
class ExtiInputFor final : public ExtiInput {
public:
	using ExtiInput::ExtiInput;

protected:
	void sendMsg(minerva::InputChanged const& msg) noexcept final {
		minerva::Dispatcher::sendMsg<kReceiver>(msg);
	}
};
```

Die Prüfung sitzt damit am tatsächlichen Sendeaufruf: Jeder Message-Typ, den der Treiber sendet, braucht eine `sendMsg()`-Überladung, und jede Überladung in `...For` wird vom Compiler geprüft. Es gibt keine separate Liste der gesendeten Typen, die vergessen werden könnte.

Das Board legt die Instanz als `ExtiInputFor<...>` an, gibt aber `ExtiInput&` zurück. `Board.h`, `Interrupts.cpp` und alle anderen Benutzer des Treibers sehen nur `ExtiInput` und müssen den Receiver nicht kennen:

```cpp
// example1: targets/h533/psal/Board.cpp
minerva::drv::ExtiInput& Board::button() noexcept {
	static minerva::drv::ExtiInputFor<config::ModuleId::ButtonModule> instance {
	    board::exti(), minerva::drv::ExtiInput::Config {board::gpioc(), kButtonPin, 0U}};
	return instance;
}
```

Kosten: pro `...For`-Instanziierung eine vtable (wenige Bytes Flash) und ein indirekter Aufruf pro Sendung. Das Objekt enthält einen vptr statt `m_receiver`, die Grösse bleibt etwa gleich. `ExtiInput` hat einen geschützten, nicht virtuellen Destruktor: Die Instanzen sind statisch und werden nie über einen Basis-Zeiger zerstört.

Für Tests kann eine eigene Ableitung `sendMsg()` überschreiben und die gesendeten Messages direkt aufzeichnen, ohne den Dispatcher.

## Review-Regeln

| Wo | Mechanismus | Review-Regel |
|---|---|---|
| Applikation, PSAL | `Dispatcher::sendMsg<kReceiver>(msg)` | keine |
| Treiber | pure virtual `sendMsg()` im Treiber, `...For<kReceiver>` implementiert sie | Treiber ruft den Dispatcher nur in `...For` auf |
| Treiber-Konfiguration (Board) | Instanz als `...For<...>` | keine: Der Treiber nimmt keine `ModuleId` entgegen |
| `RawMsg` von Hand | Aggregat direkt gefüllt, ungeprüft | nur in Tests (`testpsal::deliverUnsafe()`) |

## Abgrenzung

- **Kein Receiver zur Laufzeit:** Ein Receiver, der erst zur Laufzeit feststeht (z.B. "Antwort an den Absender, dessen ID in der Message steht"), wird nicht unterstützt. Wird so etwas nötig, muss es gezielt wieder eingeführt werden.
- **`default`-Zweig bleibt:** `kojin_assert(false, KojinAssertId::UnexpectedMessage)` in `handleRawMsg()` bleibt als Schutz zur Laufzeit, z.B. gegen beschädigte Buffer-Inhalte. Getestet wird er über `testpsal::deliverUnsafe()`.
- **Routing:** `Accepts` prüft die Zuordnung Message-Typ → Modul. Ob die Context-Composition (`route()`) eine `ModuleId` dem richtigen Modul zuführt, prüft weiterhin `CompositionTest`.
