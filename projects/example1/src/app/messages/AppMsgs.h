// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MESSAGES_APPMSGS_h
#define APP_MESSAGES_APPMSGS_h

#include <cstdint>

#include "config/TypeIds.h"

namespace messages {

	/// The button was pressed (debounced). ButtonModule -> LedModule.
	struct ButtonClicked final {
		std::uint8_t buttonIndex;
	};

	/// New LED toggle interval. ConsoleModule -> LedModule.
	struct SetBlinkInterval final {
		std::uint16_t intervalMs;
	};

	/// The LED toggle interval has changed. LedModule -> ConsoleModule.
	struct BlinkIntervalChanged final {
		std::uint16_t intervalMs;
	};

	/// Print the fixed text of HighPrioTextModule (demo of psal::HighPrioLock). ConsoleModule -> HighPrioTextModule.
	struct PrintHighPrioText final {};
} // namespace messages

#endif // APP_MESSAGES_APPMSGS_h
