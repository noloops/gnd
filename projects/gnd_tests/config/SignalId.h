// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_SIGNALID_h
#define CONFIG_SIGNALID_h

#include <cstdint>

namespace config {
	/// gnd unit tests: signals for the SignalBuffer.
	enum class SignalId : std::uint16_t {
		None = 0U,

		SignalX = 0x0042U,
		SignalY = 0x0043U,
		SignalZ = 0x0044U
	};
} // namespace config

#endif // CONFIG_SIGNALID_h
