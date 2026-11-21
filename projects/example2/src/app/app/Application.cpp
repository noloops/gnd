// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/app/Application.h"

#include "gnd/timer/Tick.h"

#include "app/AppAsserts.h"
#include "app/kojin/HighPrioModulesDispatch.h"
#include "app/kojin/LowPrioModulesDispatch.h"

#include "config/ModuleId.h"

namespace app {

	namespace {
		using HighPrio = kojin::HighPrioModulesDispatch;
		using LowPrio = kojin::LowPrioModulesDispatch;

		bool isHighPrio(config::ModuleId const moduleId) noexcept {
			return (moduleId >= HighPrio::kModuleIdFirst) && (moduleId <= HighPrio::kModuleIdLast);
		}

		bool isLowPrio(config::ModuleId const moduleId) noexcept {
			return (moduleId >= LowPrio::kModuleIdFirst) && (moduleId <= LowPrio::kModuleIdLast);
		}
	} // namespace

	void Application::start() noexcept {
		m_lowPrio.start(); // first: the console greeting comes before the first message
		m_highPrio.start();
	}

	void Application::push(gnd::RawMsg const& rawMsg) noexcept {
		if (isHighPrio(rawMsg.receiver)) {
			m_highPrio.push(rawMsg);
		} else if (isLowPrio(rawMsg.receiver)) {
			m_lowPrio.push(rawMsg);
		} else {
			app_assert(false, AppAssertId::UnknownReceiver);
		}
	}

	void Application::pushSignal(config::ModuleId const receiver, config::SignalId const signal) noexcept {
		app_assert(isHighPrio(receiver), AppAssertId::UnknownReceiver);
		m_highPrio.pushSignal(receiver, signal);
	}

	void Application::work() noexcept {
		m_lowPrio.work();
	}

	void Application::workHighPrio() noexcept {
		m_highPrio.work(gnd::timer::getTick());
	}

	void Application::takeBufferUsages(BufferUsages& usages) noexcept {
		usages = BufferUsages {m_highPrio.getMessageBufferUsage(), m_highPrio.getSignalBufferUsage(),
		                       m_lowPrio.getMessageBufferUsage()};
	}
} // namespace app
