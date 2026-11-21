// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/app/Application.h"

#include "gnd/timer/Tick.h"

#include "app/AppAsserts.h"
#include "app/kojin/HighPrioModulesDispatch.h"
#include "app/kojin/LowPrioModulesDispatch.h"

#include "config/ModuleId.h"

namespace app {

	void Application::start() noexcept {
		m_lowPrio.start();
	}

	void Application::push(gnd::RawMsg const& rawMsg) noexcept {
		using HighPrio = kojin::HighPrioModulesDispatch;
		using LowPrio = kojin::LowPrioModulesDispatch;
		config::ModuleId const receiver {rawMsg.receiver};
		if ((receiver >= HighPrio::kModuleIdFirst) && (receiver <= HighPrio::kModuleIdLast)) {
			m_highPrio.push(rawMsg);
		} else if ((receiver >= LowPrio::kModuleIdFirst) && (receiver <= LowPrio::kModuleIdLast)) {
			m_lowPrio.push(rawMsg);
		} else {
			app_assert(false, AppAssertId::UnknownReceiver);
		}
	}

	void Application::work() noexcept {
		m_lowPrio.work(gnd::timer::getTick());
	}

	void Application::workHighPrio() noexcept {
		m_highPrio.work(gnd::timer::getTick());
	}
} // namespace app
