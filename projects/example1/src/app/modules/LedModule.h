// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_LEDMODULE_h
#define APP_MODULES_LEDMODULE_h

#include <cstdint>

#include "gnd/timer/TimeoutManager.h"
#include "gnd/timer/Timer.h"

#include "app/messages/AppMsgs.h"
#include "app/modules/ModuleBase.h"

namespace app {

	/// Makes the LED blink (low-priority context). A button press switches between slow and fast; the
	/// toggle interval can also be set from the console. Every change is reported to ConsoleModule.
	class LedModule final : private ModuleBase {
	public:
		static constexpr std::uint16_t kSlowIntervalMs {500U};
		static constexpr std::uint16_t kFastIntervalMs {100U};
		static constexpr std::uint16_t kMinIntervalMs {10U};

		explicit LedModule(gnd::timer::TimeoutManager& timeoutManager) noexcept;
		~LedModule() noexcept;

		/// Starts blinking.
		void start() noexcept;

		void handleMsg(messages::ButtonClicked const& msg) noexcept;
		void handleMsg(messages::SetBlinkInterval const& msg) noexcept;
		void handleTimeout(gnd::timer::TimerId timerId) noexcept;

		[[nodiscard]] std::uint16_t intervalMs() const noexcept {
			return m_intervalMs;
		}

	private:
		using BlinkTimer = gnd::timer::Timer<1U>;

		void setInterval(std::uint16_t intervalMs) noexcept;

		BlinkTimer m_blinkTimer {};
		std::uint16_t m_intervalMs {kSlowIntervalMs};
	};
} // namespace app

#endif // APP_MODULES_LEDMODULE_h
