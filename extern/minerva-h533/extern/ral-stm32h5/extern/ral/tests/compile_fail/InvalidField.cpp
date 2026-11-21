// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: hi and lo swapped.
#include "ral/Field.h"

#include <cstdint>

enum class Bad : std::uint32_t {
	STOP = ral::bits<12U, 13U>(),
};
