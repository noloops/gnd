// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/app/ApplicationHighPrio.h"

#include "app/AppAsserts.h"
#include "app/kojin/HighPrioModulesDispatch.h"

namespace app {

	void ApplicationHighPrio::push(gnd::RawMsg const& rawMsg) noexcept {
		// A full buffer is a sizing error in this example. A real application may count, report or
		// throttle here instead.
		app_assert(m_buffer.push(rawMsg), AppAssertId::BufferFull);
	}

	void ApplicationHighPrio::work(gnd::timer::Tick const now) noexcept {
		// Strategy: all messages first, then all expired timeouts. Others are possible, e.g. signals with priority
		// before each message and each timeout (example2, ApplicationHighPrio::work()).
		gnd::RawMsg rawMsg {};
		while (m_buffer.peek(rawMsg)) {
			kojin::HighPrioModulesDispatch::route(m_modules, rawMsg);
			m_buffer.release();
		}
		gnd::timer::TimeoutElement timeout {};
		while (m_timeoutManager.nextTimeout(now, timeout)) {
			kojin::HighPrioModulesDispatch::route(m_modules, timeout);
		}
	}
} // namespace app
