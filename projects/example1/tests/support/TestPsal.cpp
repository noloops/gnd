// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Test PSAL: mock implementations of the PSAL interface and Dispatcher::sendRawMsg.
// Link-time hooks (getTick, CriticalSection, core_assert_hook) live in GndMocks.cpp
// so they can be shared with the gnd unit tests.

#include "support/TestPsal.h"

#include <cstdio>
#include <cstdlib>

#include "gnd/RawMsg.h"
#include "minerva/Dispatcher.h"

#include "psal/HighPrioLock.h"
#include "psal/Led.h"
#include "psal/SerialPort.h"

namespace testpsal {
	State& state() {
		static State instance {};
		return instance;
	}

	void reset() {
		state() = State {};
	}

	void advanceTick(gnd::timer::Tick const ticks) {
		state().tick += ticks;
	}
} // namespace testpsal

namespace psal {
	HighPrioLock::HighPrioLock() noexcept : m_saved {testpsal::state().highPrioLocked ? 1U : 0U} {
		testpsal::state().highPrioLocked = true;
	}

	HighPrioLock::~HighPrioLock() {
		testpsal::state().highPrioLocked = (m_saved != 0U);
	}

	void Led::toggle() noexcept {
		++testpsal::state().ledToggles;
	}

	// NOLINTNEXTLINE(bugprone-exception-escape): test mock, out-of-memory terminates here
	void SerialPort::write(char const* const pText) noexcept {
		testpsal::state().serialOutput += pText;
	}
} // namespace psal

namespace minerva {
	// NOLINTNEXTLINE(bugprone-exception-escape): test mock, out-of-memory terminates here
	void Dispatcher::sendRawMsg(gnd::RawMsg const& rawMsg) noexcept {
		testpsal::state().sentMsgs.record(rawMsg);
		if (testpsal::state().highPrioLocked) {
			++testpsal::state().msgsSentWhileHighPrioLocked;
		}
	}
} // namespace minerva
