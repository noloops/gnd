// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_VERSION_h
#define MINERVA_VERSION_h

#include <cstdint>

#include "gnd/Version.h"

namespace minerva {

	// Version of minerva. Its direct user checks it for equality with a static_assert (no ranges), e.g.
	// minerva-h533 or the application. Not included by the library itself: only the version check of the
	// application includes it, so that every version error points to that one file.
	inline constexpr std::uint32_t kVersion {5U};

	// Each library checks the library directly below it; the user of minerva does not check gnd again.
	static_assert(gnd::kVersion == 2U, "minerva requires gnd version 2");
} // namespace minerva

#endif // MINERVA_VERSION_h
