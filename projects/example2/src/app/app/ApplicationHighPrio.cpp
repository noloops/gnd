// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/app/ApplicationHighPrio.h"

#include "app/AppAsserts.h"
#include "app/kojin/HighPrioModulesDispatch.h"

namespace app {

	void ApplicationHighPrio::start() noexcept {
		kojin::HighPrioModulesDispatch::start(m_modules);
	}

	void ApplicationHighPrio::push(gnd::RawMsg const& rawMsg) noexcept {
		// A full buffer is a sizing error in this example. A real application may count, report or
		// throttle here instead.
		app_assert(m_buffer.push(rawMsg), AppAssertId::BufferFull);
	}

	void ApplicationHighPrio::pushSignal(config::ModuleId const receiver, config::SignalId const signal) noexcept {
		app_assert(m_signalBuffer.push(receiver, signal), AppAssertId::BufferFull);
	}

	void ApplicationHighPrio::work(gnd::timer::Tick const now) noexcept {
		gnd::buffer::SignalElement signal {};
		gnd::RawMsg rawMsg {};
		gnd::timer::TimeoutElement timeout {};
		bool pending {true};
		while (pending) {
			// Strategy: signals first, then one message or one timeout, then the signals again. Others are
			// possible, e.g. all messages first, then all expired timeouts (example1, ApplicationHighPrio::work()).
			if (m_signalBuffer.pop(signal)) {
				kojin::HighPrioModulesDispatch::route(m_modules, signal);
			} else if (m_buffer.peek(rawMsg)) {
				kojin::HighPrioModulesDispatch::route(m_modules, rawMsg);
				m_buffer.release();
			} else if (m_timeoutManager.nextTimeout(now, timeout)) {
				kojin::HighPrioModulesDispatch::route(m_modules, timeout);
			} else {
				pending = false;
			}
		}
	}
} // namespace app
