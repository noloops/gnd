// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_DRIVERMSGS_h
#define MINERVA_DRIVERMSGS_h

#include <cstdint>

// The application registers the TypeIds of these messages in config/TypeIds.h (config contract).
#include "config/TypeIds.h"

namespace minerva {

	/// Messages that drivers send from their callbacks (usually in interrupt context).

	/// A digital input has changed state (e.g. button, unfiltered).
	struct InputChanged final {
		std::uint8_t inputIndex;
		bool active;
	};

	/// A byte was received over a serial interface.
	struct SerialRx final {
		std::uint8_t data;
	};
} // namespace minerva

#endif // MINERVA_DRIVERMSGS_h
