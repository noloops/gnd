// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Entry point on the Nucleo-H533RE. Startup code (startup_stm32h533xx.s in minerva-h533/third_party) calls
// SystemInit() and main().

#include "gnd/CriticalSection.h"
#include "gnd/RawMsg.h"
#include "minerva/Dispatcher.h"

#include "psal/Board.h"

#include "app/AppAsserts.h"
#include "app/app/Application.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

#include "stm32h5xx.h"

// Core register SCB->ICSR via CMSIS (memory-mapped I/O, DEV-002).

namespace {
	// Set in main() before interrupts are enabled.
	app::Application* g_pApplication {nullptr};
} // namespace

int main() {
	psal::h533::Board::init();

	static app::Application application {};
	g_pApplication = &application;
	application.start();

	psal::h533::Board::enableInterrupts();

	while (true) {
		application.work();

		// Sleep only if both contexts have nothing to process. Check inside a CriticalSection so that no message
		// is lost between the check and __WFI(); __WFI() also wakes up while interrupts are locked, the interrupt
		// then runs when the CriticalSection ends. Timeouts do not count: the 1 ms tick wakes the system anyway.
		gnd::CriticalSection const lock {};
		if (!application.isHighPrioIdle()) {
			// High-priority work is pending. PendSV is normally set already (sendRawMsg() sets it); setting it again
			// only protects against a lost trigger: the work then runs right after the CriticalSection instead of
			// waiting for the next tick (at most 1 ms).
			SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
		} else if (application.isLowPrioIdle()) {
			__WFI();
		} else {
			// Only low-priority work is pending: the next work() right away, without PendSV.
		}
	}
}

extern "C" {

/// High-priority context (lowest interrupt priority, only interrupts main()).
void PendSV_Handler() {
	app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
	g_pApplication->workHighPrio();
}
}

namespace minerva {

	void Dispatcher::sendRawMsg(gnd::RawMsg const& rawMsg) noexcept {
		app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
		g_pApplication->push(rawMsg);
		// Strategy: trigger the high-priority context only if it has work. Others are possible, e.g. always set
		// PendSV (an empty workHighPrio() is harmless) or decide by the receiver's context.
		gnd::CriticalSection const lock {}; // isHighPrioIdle() requires locked interrupts
		if (!g_pApplication->isHighPrioIdle()) {
			SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
		}
	}

	void Dispatcher::sendSignal(config::ModuleId const receiver, config::SignalId const signal) noexcept {
		app::app_assert(g_pApplication != nullptr, app::AppAssertId::NoApplication);
		g_pApplication->pushSignal(receiver, signal);
		// Optimization: in this application only high-priority modules receive signals, so there is no check.
		// If low-priority modules receive signals as well, check like sendRawMsg().
		SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
	}
} // namespace minerva
