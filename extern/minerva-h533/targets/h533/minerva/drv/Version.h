// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_DRV_VERSION_h
#define MINERVA_DRV_VERSION_h

#include <cstdint>

#include "minerva/Version.h"

namespace minerva::drv {

	// Version of minerva-h533. The application checks it for equality with a static_assert (no ranges). Not
	// included by the library itself: only the version check of the application includes it, so that every
	// version error points to that one file.
	inline constexpr std::uint32_t kVersion {8U};

	// Each library checks the library directly below it.
	static_assert(minerva::kVersion == 5U, "minerva-h533 requires minerva version 5");
} // namespace minerva::drv

#endif // MINERVA_DRV_VERSION_h
