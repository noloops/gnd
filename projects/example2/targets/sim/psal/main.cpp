// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Console simulation of example2 (terminal of the devcontainer): same application as on the Nucleo board, with
// hardware and interrupts simulated in real time (1 tick = 1 ms). The sensors are simulated behind psal::I2c1.
//
// Keys (no echo, the console echoes): characters and Enter go to the serial input as a terminal sends them,
// F1 / F2 / F3 / F4 = disconnect / connect the simulated STTS22H / LPS22DF / SHT40 / LSM6DSV16X, Esc = quit.

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <thread>

#include "gnd/RawMsg.h"
#include "minerva/Dispatcher.h"
#include "minerva/DriverMsgs.h"

#include "psal/Keyboard.h"
#include "psal/Simulation.h"

#include "app/AppAsserts.h"
#include "app/app/Application.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace {
	void printConnected(char const* const pName, bool const connected) noexcept {
		static_cast<void>(std::printf("\n[sim] %s %s\n", pName, connected ? "connected" : "disconnected"));
	}

	// Set in main() before the first simulated interrupt.
	app::Application* g_pApplication {nullptr};

	/// Like a PendSV: runs as soon as requested, ahead of the main context.
	void runHighPrioIfRequested() noexcept {
		while (psal::sim::Simulation::takeHighPrioRequest()) {
			app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
			g_pApplication->workHighPrio();
		}
	}

	/// Like the serial driver interrupt.
	void sendSerial(char const data) noexcept {
		minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(
		    minerva::SerialRx {static_cast<std::uint8_t>(data)});
	}

	/// One simulated 1 ms tick interrupt; the I2C interrupts are simulated in the same step.
	void tick() noexcept {
		psal::sim::Simulation::advanceTick(1U);
		psal::sim::Simulation::completeI2c1Transfer();
		psal::sim::Simulation::requestHighPrio(); // like TIM2_IRQHandler on the board
		runHighPrioIfRequested();
	}

	/// Processes all pending keys. Returns false on Esc.
	bool handleKeys(psal::sim::Keyboard const& keyboard) noexcept {
		using psal::sim::Key;
		for (std::optional<Key> key {keyboard.read()}; key.has_value(); key = keyboard.read()) {
			switch (key->type) {
				case Key::Type::Character:
					sendSerial(key->character);
					break;
				case Key::Type::Function:
					if (key->number == 1U) {
						printConnected("STTS22H", psal::sim::Simulation::toggleStts22hConnected());
					} else if (key->number == 2U) {
						printConnected("LPS22DF", psal::sim::Simulation::toggleLps22dfConnected());
					} else if (key->number == 3U) {
						printConnected("SHT40", psal::sim::Simulation::toggleSht40Connected());
					} else if (key->number == 4U) {
						printConnected("LSM6DSV16X", psal::sim::Simulation::toggleLsm6dsv16xConnected());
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

	static_cast<void>(std::fputs("example2 simulation: type commands for the console, F1..F4 = disconnect/connect "
	                             "STTS22H/LPS22DF/SHT40/LSM6DSV16X, Esc = quit\n",
	                             stdout));

	static app::Application application {};
	g_pApplication = &application;
	application.start();

	constexpr std::chrono::milliseconds kTickPeriod {1};
	// A larger gap: the program was halted (debugger). More than three times the measured duration of a sleep of
	// 1 ms (at most about 1.5 ms in the devcontainer).
	constexpr std::chrono::milliseconds kMaxCatchUp {5};
	Clock::time_point lastTick {Clock::now()}; // real time of the last simulated tick interrupt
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
			tick();
		}

		running = handleKeys(keyboard);
		runHighPrioIfRequested();
		application.work();
		runHighPrioIfRequested();

		if (application.isHighPrioIdle() && application.isLowPrioIdle()) {
			std::this_thread::sleep_for(std::chrono::milliseconds {1}); // like __WFI() on the board
		}
	}
	static_cast<void>(std::fputs("\n", stdout));
	return 0;
}

namespace minerva {

	void Dispatcher::sendRawMsg(gnd::RawMsg const& rawMsg) noexcept {
		app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
		g_pApplication->push(rawMsg);
		// Like on the board: trigger the high-priority context only if it has work.
		if (!g_pApplication->isHighPrioIdle()) {
			psal::sim::Simulation::requestHighPrio(); // like PendSV on the board
		}
	}

	void Dispatcher::sendSignal(config::ModuleId const receiver, config::SignalId const signal) noexcept {
		app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
		g_pApplication->pushSignal(receiver, signal);
		// Like on the board: only high-priority modules receive signals, so there is no check.
		psal::sim::Simulation::requestHighPrio(); // like PendSV on the board
	}
} // namespace minerva
