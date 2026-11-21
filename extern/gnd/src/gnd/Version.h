// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_VERSION_h
#define GND_VERSION_h

#include <cstdint>

namespace gnd {

	// Version of gnd. Its direct user checks it for equality with a static_assert (no ranges): minerva,
	// or an application that uses no library above gnd. Not included by the library itself: only the
	// version check of the application includes it, so that every version error points to that one file.
	inline constexpr std::uint32_t kVersion {2U};
} // namespace gnd

#endif // GND_VERSION_h
