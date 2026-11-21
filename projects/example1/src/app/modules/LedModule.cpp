// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/LedModule.h"

#include "minerva/Dispatcher.h"

#include "psal/Led.h"

#include "app/AppAsserts.h"

#include "config/ModuleId.h"

namespace app {

	LedModule::LedModule(gnd::timer::TimeoutManager& timeoutManager) noexcept
	    : ModuleBase {config::ModuleId::LedModule, timeoutManager} {}

	LedModule::~LedModule() noexcept {
		stopTimer(m_blinkTimer);
	}

	void LedModule::start() noexcept {
		startTimer(m_blinkTimer, m_intervalMs);
	}

	void LedModule::handleMsg(messages::ButtonClicked const& /*msg*/) noexcept {
		setInterval((m_intervalMs == kSlowIntervalMs) ? kFastIntervalMs : kSlowIntervalMs);
	}

	void LedModule::handleMsg(messages::SetBlinkInterval const& msg) noexcept {
		setInterval((msg.intervalMs < kMinIntervalMs) ? kMinIntervalMs : msg.intervalMs);
	}

	void LedModule::handleTimeout(gnd::timer::TimerId const timerId) noexcept {
		switch (timerId) {
			case BlinkTimer::kId:
				psal::Led::toggle();
				startTimer(m_blinkTimer, m_intervalMs);
				break;
			default:
				app_assert(false, AppAssertId::UnexpectedTimeout);
				break;
		}
	}

	void LedModule::setInterval(std::uint16_t const intervalMs) noexcept {
		m_intervalMs = intervalMs;
		startTimer(m_blinkTimer, m_intervalMs); // continue immediately with the new interval
		minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(
		    messages::BlinkIntervalChanged {m_intervalMs});
	}
} // namespace app
