// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// PSAL for the console simulation: implementation of the PSAL interface and the link-time hooks of gnd.
//
// Output: the serial text is printed as is; the LED state ('O' on, 'X' off) is shown as a single character
// at the end of the last line. Before any other output it is removed with a backspace and then printed again.

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "gnd/CriticalSection.h"
#include "gnd/internal/AssertHandler.h"
#include "gnd/timer/Tick.h"

#include "psal/HighPrioLock.h"
#include "psal/Led.h"
#include "psal/SerialPort.h"

#include "psal/Simulation.h"

#include "app/AppAsserts.h"

namespace {
	struct SimulationState final {
		gnd::timer::Tick tick;
		bool highPrioRequested;
		bool highPrioLocked;  // a psal::HighPrioLock is held
		bool highPrioRunning; // Simulation::workHighPrio() is running
		bool ledOn;
		bool ledShown; // LED character is at the end of the last line
	};

	SimulationState g_state {0U, false, false, false, false, false};

	void hideLed() noexcept {
		if (g_state.ledShown) {
			static_cast<void>(std::fputs("\b \b", stdout));
			g_state.ledShown = false;
		}
	}

	/// Runs the high-priority context until no request is left, unless it is locked or already running.
	void runPendingHighPrio() noexcept {
		if (g_state.highPrioLocked || g_state.highPrioRunning) {
			return;
		}
		g_state.highPrioRunning = true;
		while (g_state.highPrioRequested) {
			g_state.highPrioRequested = false;
			psal::sim::Simulation::workHighPrio();
		}
		g_state.highPrioRunning = false;
	}

	void showLed() noexcept {
		static_cast<void>(std::fputc(g_state.ledOn ? 'O' : 'X', stdout));
		static_cast<void>(std::fflush(stdout));
		g_state.ledShown = true;
	}
} // namespace

namespace psal::sim {
	void Simulation::advanceTick(gnd::timer::Tick const ticks) noexcept {
		g_state.tick += ticks;
	}

	void Simulation::requestHighPrio() noexcept {
		g_state.highPrioRequested = true;
		runPendingHighPrio();
	}
} // namespace psal::sim

namespace psal {
	HighPrioLock::HighPrioLock() noexcept : m_saved {g_state.highPrioLocked ? 1U : 0U} {
		app::app_assert(!g_state.highPrioRunning, app::AppAssertId::HighPrioLockInInterrupt);
		g_state.highPrioLocked = true;
	}

	HighPrioLock::~HighPrioLock() {
		g_state.highPrioLocked = (m_saved != 0U);
		runPendingHighPrio(); // like a pending PendSV after BASEPRI is restored
	}

	void Led::toggle() noexcept {
		g_state.ledOn = !g_state.ledOn;
		hideLed();
		showLed();
	}

	void SerialPort::write(char const* const pText) noexcept {
		hideLed();
		static_cast<void>(std::fputs(pText, stdout));
		showLed();
	}
} // namespace psal

namespace gnd::timer {
	Tick getTick() noexcept {
		return g_state.tick;
	}
} // namespace gnd::timer

namespace gnd {
	// The simulation runs in one thread without interrupts.
	CriticalSection::CriticalSection() noexcept { // NOLINT(modernize-use-equals-default): no interrupts
	}

	CriticalSection::~CriticalSection() { // NOLINT(modernize-use-equals-default): no interrupts
	}
} // namespace gnd

namespace gnd::internal {
	void core_assert_hook(config::ScopeId const scopeId, std::uint32_t const arg) noexcept {
		hideLed();
		static_cast<void>(std::fflush(stdout));
		static_cast<void>(std::fprintf(stderr, "\nCORE_ASSERT scope=%lu arg=%lu;\n",
		                               static_cast<unsigned long>(scopeId), static_cast<unsigned long>(arg)));
		std::abort();
	}
} // namespace gnd::internal
