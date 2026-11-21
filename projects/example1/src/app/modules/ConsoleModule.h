// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_CONSOLEMODULE_h
#define APP_MODULES_CONSOLEMODULE_h

#include <cstdint>

#include "minerva/DriverMsgs.h"

#include "app/messages/AppMsgs.h"

namespace app {

	/// Console over the serial connection (low-priority context).
	///
	/// Commands (one character each): 'f' = blink fast, 's' = blink slowly, '?' = help.
	/// Reports every change to the blink interval.
	///
	/// Demo of psal::HighPrioLock: 'g' (good) and 'b' (bad) print a line and send HighPrioTextModule a message in
	/// the middle of it. 'g' holds the lock: the high-priority text follows the complete line. 'b' does not: the
	/// high-priority context interrupts at once and its text tears the line apart.
	class ConsoleModule final {
	public:
		static constexpr char kFastCommand {'f'};
		static constexpr char kSlowCommand {'s'};
		static constexpr char kHelpCommand {'?'};
		static constexpr char kGoodCommand {'g'};
		static constexpr char kBadCommand {'b'};

		ConsoleModule() noexcept = default;

		/// Prints the greeting and the help.
		void start() noexcept;

		void handleMsg(minerva::SerialRx const& msg) noexcept;
		void handleMsg(messages::BlinkIntervalChanged const& msg) noexcept;

		// Not copyable or movable.
		ConsoleModule(ConsoleModule const&)            = delete;
		ConsoleModule& operator=(ConsoleModule const&) = delete;
		ConsoleModule(ConsoleModule&&)                 = delete;
		ConsoleModule& operator=(ConsoleModule&&)      = delete;

	private:
		static void printHelp() noexcept;
		static void requestInterval(std::uint16_t intervalMs) noexcept;
		static void printWithHighPrioText(char command) noexcept;
	};
} // namespace app

#endif // APP_MODULES_CONSOLEMODULE_h
