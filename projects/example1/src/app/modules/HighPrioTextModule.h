// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_HIGHPRIOTEXTMODULE_h
#define APP_MODULES_HIGHPRIOTEXTMODULE_h

#include "app/messages/AppMsgs.h"

namespace app {

	/// Demo of psal::HighPrioLock (high-priority context): prints a fixed text on every PrintHighPrioText.
	/// ConsoleModule sends the message in the middle of a line, once with and once without the lock.
	class HighPrioTextModule final {
	public:
		static constexpr char const* kText {"HIGH-PRIO TEXT\r\n"};

		HighPrioTextModule() noexcept = default;

		void handleMsg(messages::PrintHighPrioText const& msg) noexcept;

		// Not copyable or movable.
		HighPrioTextModule(HighPrioTextModule const&)            = delete;
		HighPrioTextModule& operator=(HighPrioTextModule const&) = delete;
		HighPrioTextModule(HighPrioTextModule&&)                 = delete;
		HighPrioTextModule& operator=(HighPrioTextModule&&)      = delete;
	};
} // namespace app

#endif // APP_MODULES_HIGHPRIOTEXTMODULE_h
