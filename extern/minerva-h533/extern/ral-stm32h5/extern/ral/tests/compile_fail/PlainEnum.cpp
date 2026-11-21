// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: a plain enum as register type.
#include "ral/Reg.h"

#include <cstdint>

enum Plain : std::uint32_t { A };
ral::Reg<Plain> r {};
