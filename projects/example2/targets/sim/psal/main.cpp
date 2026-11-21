// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Console simulation of example2 (Windows): same application as on the Nucleo board, with hardware and
// interrupts simulated in real time (1 tick = 1 ms). The sensors are simulated behind psal::I2c1.
//
// Keys (no echo, the console echoes): characters and Enter go to the serial input as a terminal sends them,
// F1 / F2 / F3 / F4 = disconnect / connect the simulated STTS22H / LPS22DF / SHT40 / LSM6DSV16X, Esc = quit.

#include <conio.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>

#include "gnd/RawMsg.h"
#include "gnd/timer/Tick.h"
#include "minerva/Dispatcher.h"
#include "minerva/DriverMsgs.h"

#include "psal/Simulation.h"

#include "app/AppAsserts.h"
#include "app/app/Application.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace {
	using gnd::timer::Tick;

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
	bool handleKeys() noexcept {
		constexpr int kFunctionKeyPrefix {0};    // first code of F1 .. F10
		constexpr int kExtendedKeyPrefix {0xE0}; // first code of arrow keys etc.
		constexpr int kEscapeKey {27};

		while (_kbhit() != 0) {
			int const key {_getch()};
			if ((key == kFunctionKeyPrefix) || (key == kExtendedKeyPrefix)) {
				int const code {_getch()}; // function and arrow keys deliver a second code
				constexpr int kF1 {59};    // second code
				constexpr int kF2 {60};
				constexpr int kF3 {61};
				constexpr int kF4 {62};
				if ((key == kFunctionKeyPrefix) && (code == kF1)) {
					printConnected("STTS22H", psal::sim::Simulation::toggleStts22hConnected());
				} else if ((key == kFunctionKeyPrefix) && (code == kF2)) {
					printConnected("LPS22DF", psal::sim::Simulation::toggleLps22dfConnected());
				} else if ((key == kFunctionKeyPrefix) && (code == kF3)) {
					printConnected("SHT40", psal::sim::Simulation::toggleSht40Connected());
				} else if ((key == kFunctionKeyPrefix) && (code == kF4)) {
					printConnected("LSM6DSV16X", psal::sim::Simulation::toggleLsm6dsv16xConnected());
				} else {
					// other function and arrow keys are ignored
				}
			} else if (key == kEscapeKey) {
				return false;
			} else {
				sendSerial(static_cast<char>(key));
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

	Clock::time_point const start {Clock::now()};
	Tick now {0U};
	bool running {true};
	while (running) {
		// Catch up with real time: one tick interrupt per elapsed millisecond.
		Tick const elapsed {static_cast<Tick>(
		    std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count())};
		while (now != elapsed) {
			++now;
			tick();
		}

		running = handleKeys();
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
