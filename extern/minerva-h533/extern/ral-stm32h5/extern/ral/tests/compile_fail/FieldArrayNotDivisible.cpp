// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: 8 bits are no whole number of fields of 3 bits.
#include "ral/Field.h"

#include <cstdint>

enum class Bad : std::uint32_t {
	X_0_1 = ral::bits_array<7U, 0U, 3U>(),
};
