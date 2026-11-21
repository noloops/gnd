// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: a bit position above 31.
#include "ral/Field.h"

#include <cstdint>

enum class Bad : std::uint32_t {
	X = ral::bit<32U>(),
};
