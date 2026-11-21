// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_SIGNALID_h
#define CONFIG_SIGNALID_h

#include <cstdint>

namespace config {
	/// example1 does not use signals (no SignalBuffer). The header is still required
	/// because gnd always builds SignalBuffer as well.
	enum class SignalId : std::uint16_t {
		None = 0U
	};
} // namespace config

#endif // CONFIG_SIGNALID_h
