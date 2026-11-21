// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_SIM_SIMULATION_h
#define PSAL_SIM_SIMULATION_h

#include "gnd/timer/Tick.h"

namespace psal::sim {

	/// State of the console simulation (replaces hardware timer, PendSV and the I2C interrupts).
	class Simulation final {
	public:
		static void advanceTick(gnd::timer::Tick ticks) noexcept;

		/// Set by Dispatcher::sendRawMsg() and Dispatcher::sendSignal(); the simulation loop then calls Application::workHighPrio().
		static void requestHighPrio() noexcept;
		[[nodiscard]] static bool takeHighPrioRequest() noexcept;

		/// Like the I2C interrupts: completes a running I2C1 transfer with the simulated sensors and sends
		/// I2c1Done. Called once per tick, so a transfer takes up to 1 ms.
		static void completeI2c1Transfer() noexcept;

		/// Disconnects a simulated sensor or connects it again (disconnected: it does not acknowledge its
		/// address). Returns true if it is connected now.
		static bool toggleStts22hConnected() noexcept;
		static bool toggleLps22dfConnected() noexcept;
		static bool toggleSht40Connected() noexcept;
		static bool toggleLsm6dsv16xConnected() noexcept;
	};
} // namespace psal::sim

#endif // PSAL_SIM_SIMULATION_h
