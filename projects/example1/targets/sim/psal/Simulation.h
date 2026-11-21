// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_SIM_SIMULATION_h
#define PSAL_SIM_SIMULATION_h

#include "gnd/timer/Tick.h"

namespace psal::sim {

	/// State of the console simulation (replaces hardware timer and PendSV).
	class Simulation final {
	public:
		static void advanceTick(gnd::timer::Tick ticks) noexcept;

		/// Like setting PendSV: workHighPrio() runs at once and ahead of the interrupted code. While a
		/// psal::HighPrioLock is held or the high-priority context is already running, the request waits and runs
		/// as soon as that ends. Called by Dispatcher::sendRawMsg() and the simulated tick interrupt.
		static void requestHighPrio() noexcept;

		/// Runs Application::workHighPrio(); defined in main.cpp, which owns the Application.
		static void workHighPrio() noexcept;
	};
} // namespace psal::sim

#endif // PSAL_SIM_SIMULATION_h
