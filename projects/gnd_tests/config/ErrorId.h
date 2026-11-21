// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_ERRORID_h
#define CONFIG_ERRORID_h

#include <cstdint>

namespace config {
	/// gnd unit tests: error codes for the status (strictly separate from the modules' assert IDs).
	enum class ErrorId : std::uint32_t {
		None    = 0U,
		Unknown = 1U,

		TestErrorA = 1000U,
		TestErrorB = 1001U
	};
} // namespace config

#endif // CONFIG_ERRORID_h
