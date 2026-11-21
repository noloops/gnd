// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_SCOPEID_h
#define CONFIG_SCOPEID_h

#include <cstdint>

namespace config {
	/// gnd unit tests: assert scopes.
	enum class ScopeId : std::uint32_t {
		GndScope           = 0U,
		GndDispatcherScope = 1U,
		GndStatusScope     = 2U,
		TestScope          = 3U
	};
} // namespace config

#endif // CONFIG_SCOPEID_h
