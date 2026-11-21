// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/ButtonModule.h"

#include "minerva/Dispatcher.h"

#include "app/AppAsserts.h"
#include "app/messages/AppMsgs.h"

#include "config/ModuleId.h"

namespace app {

	ButtonModule::ButtonModule(gnd::timer::TimeoutManager& timeoutManager) noexcept
	    : ModuleBase {config::ModuleId::ButtonModule, timeoutManager} {}

	ButtonModule::~ButtonModule() noexcept {
		stopTimer(m_debounceTimer);
	}

	void ButtonModule::handleMsg(minerva::InputChanged const& msg) noexcept {
		m_lastLevel = msg.active;
		startTimer(m_debounceTimer, kDebounceTime); // every edge restarts the debounce time
	}

	void ButtonModule::handleTimeout(gnd::timer::TimerId const timerId) noexcept {
		switch (timerId) {
			case DebounceTimer::kId:
				if (m_lastLevel && !m_stableLevel) {
					minerva::Dispatcher::sendMsg<config::ModuleId::LedModule>(messages::ButtonClicked {0U});
				}
				m_stableLevel = m_lastLevel;
				break;
			default:
				app_assert(false, AppAssertId::UnexpectedTimeout);
				break;
		}
	}
} // namespace app
