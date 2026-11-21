// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_SIGNALID_h
#define CONFIG_SIGNALID_h

#include <cstdint>

namespace config {
	enum class SignalId : std::uint16_t {
		None = 0U,
		Heartbeat = 1U,
		StartMeasurement = 2U
	};
} // namespace config

#endif // CONFIG_SIGNALID_h
