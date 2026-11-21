// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_BUTTONMODULE_h
#define APP_MODULES_BUTTONMODULE_h

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"
#include "gnd/timer/Timer.h"
#include "minerva/DriverMsgs.h"

#include "app/modules/ModuleBase.h"

namespace app {

	/// Debounces the button (high-priority context). Every edge arrives unfiltered from the driver as InputChanged;
	/// it is only accepted once the level has been stable for kDebounceTime. A stable change to "pressed" is reported
	/// to LedModule as ButtonClicked (across the context boundary).
	class ButtonModule final : private ModuleBase {
	public:
		static constexpr gnd::timer::Tick kDebounceTime {30U};

		explicit ButtonModule(gnd::timer::TimeoutManager& timeoutManager) noexcept;
		~ButtonModule() noexcept;

		void handleMsg(minerva::InputChanged const& msg) noexcept;
		void handleTimeout(gnd::timer::TimerId timerId) noexcept;

	private:
		using DebounceTimer = gnd::timer::Timer<1U>;

		DebounceTimer m_debounceTimer {};
		bool m_lastLevel {false};   // last reported (unfiltered) level
		bool m_stableLevel {false}; // debounced level
	};
} // namespace app

#endif // APP_MODULES_BUTTONMODULE_h
