// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: a field array above bit 31.
#include "ral/Field.h"

#include <cstdint>

enum class Bad : std::uint32_t {
	X_0_16 = ral::bit_array<32U, 16U>(),
};
