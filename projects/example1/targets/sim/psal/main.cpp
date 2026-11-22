// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Console simulation of example1 (terminal of the devcontainer): same application as on the Nucleo board, with
// hardware and interrupts simulated in real time (1 tick = 1 ms).
//
// Keys (no echo): F1 = button click, F2 = glitch (too short, must be filtered by the debouncing),
// Esc = quit, any other key = serial input followed by CR, just as a terminal sends it.
//
// The high-priority context runs like PendSV: at once when requested, also in the middle of a low-priority
// handler (see Simulation::requestHighPrio()).

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <thread>

#include "gnd/RawMsg.h"
#include "gnd/timer/Tick.h"
#include "minerva/Dispatcher.h"
#include "minerva/DriverMsgs.h"

#include "psal/Keyboard.h"
#include "psal/Simulation.h"

#include "app/AppAsserts.h"
#include "app/app/Application.h"
#include "app/modules/ButtonModule.h"

#include "config/ModuleId.h"

namespace {
	using gnd::timer::Tick;


	struct Button final {
		bool pressed;
		Tick releaseAt;
	};

	// Set in main() before the first simulated interrupt.
	app::Application* g_pApplication {nullptr};

	/// Like the button driver interrupt.
	void sendButton(bool const active) noexcept {
		minerva::Dispatcher::sendMsg<config::ModuleId::ButtonModule>(minerva::InputChanged {0U, active});
	}

	/// Like the serial driver interrupt.
	void sendSerial(char const data) noexcept {
		minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(
		    minerva::SerialRx {static_cast<std::uint8_t>(data)});
	}

	/// One simulated 1 ms tick interrupt.
	void tick(Tick const now, Button& button) noexcept {
		psal::sim::Simulation::advanceTick(1U);
		if (button.pressed && (now == button.releaseAt)) {
			button.pressed = false;
			sendButton(false);
		}
		psal::sim::Simulation::requestHighPrio(); // like TIM2_IRQHandler on the board
	}

	/// Presses the button (if not already pressed); tick() releases it after holdTime.
	void pressButton(Tick const now, Tick const holdTime, Button& button) noexcept {
		if (!button.pressed) {
			button = Button {true, now + holdTime};
			sendButton(true);
		}
	}

	/// Processes all pending keys. Returns false on Esc.
	bool handleKeys(psal::sim::Keyboard const& keyboard, Tick const now, Button& button) noexcept {
		using psal::sim::Key;
		constexpr Tick kButtonHoldTime {100U}; // longer than the debounce time: a click
		static_assert(kButtonHoldTime > app::ButtonModule::kDebounceTime, "a click must outlast the debounce time");
		constexpr Tick kGlitchHoldTime {(app::ButtonModule::kDebounceTime * 8U) / 10U}; // 80 %: filtered

		for (std::optional<Key> key {keyboard.read()}; key.has_value(); key = keyboard.read()) {
			switch (key->type) {
				case Key::Type::Character:
					sendSerial(key->character);
					sendSerial('\r');
					break;
				case Key::Type::Function:
					if (key->number == 1U) {
						pressButton(now, kButtonHoldTime, button);
					} else if (key->number == 2U) {
						pressButton(now, kGlitchHoldTime, button);
					} else {
						// other function keys are ignored
					}
					break;
				case Key::Type::Escape:
					return false;
				case Key::Type::Other:
				default:
					break; // arrow keys etc. are ignored
			}
		}
		return true;
	}
} // namespace

int main() {
	using Clock = std::chrono::steady_clock;

	static_cast<void>(
	    std::fputs("example1 simulation: F1 = button, F2 = glitch, Esc = quit, other keys = serial input\n", stdout));

	static app::Application application {};
	g_pApplication = &application;
	application.start();

	constexpr std::chrono::milliseconds kTickPeriod {1};
	// A larger gap: the program was halted (debugger). More than three times the measured duration of a sleep of
	// 1 ms (at most about 1.5 ms in the devcontainer).
	constexpr std::chrono::milliseconds kMaxCatchUp {5};
	Clock::time_point lastTick {Clock::now()}; // real time of the last simulated tick interrupt
	Tick now {0U};
	Button button {false, 0U};
	psal::sim::Keyboard const keyboard {};
	bool running {true};
	while (running) {
		// Catch up with real time: one tick interrupt per elapsed millisecond. After a halt in the debugger the
		// simulated time goes on where it stopped, as on the board (while the core is halted, at most one tick
		// interrupt is pending): firing all missed ticks at once would overflow the message buffers.
		Clock::time_point const wallTime {Clock::now()};
		if ((wallTime - lastTick) > kMaxCatchUp) {
			lastTick = wallTime - kTickPeriod;
		}
		while ((wallTime - lastTick) >= kTickPeriod) {
			lastTick += kTickPeriod;
			++now;
			tick(now, button);
		}

		running = handleKeys(keyboard, now, button);
		application.work();

		if (application.isHighPrioIdle() && application.isLowPrioIdle()) {
			std::this_thread::sleep_for(std::chrono::milliseconds {1}); // like __WFI() on the board
		}
	}
	static_cast<void>(std::fputs("\n", stdout));
	return 0;
}

namespace psal::sim {
	void Simulation::workHighPrio() noexcept {
		app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
		g_pApplication->workHighPrio();
	}
} // namespace psal::sim

namespace minerva {

	void Dispatcher::sendRawMsg(gnd::RawMsg const& rawMsg) noexcept {
		app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
		g_pApplication->push(rawMsg);
		// Like on the board: trigger the high-priority context only if it has work.
		if (!g_pApplication->isHighPrioIdle()) {
			psal::sim::Simulation::requestHighPrio(); // like PendSV on the board
		}
	}
} // namespace minerva
