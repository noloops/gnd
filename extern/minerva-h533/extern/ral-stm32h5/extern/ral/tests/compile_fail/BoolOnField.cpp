// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: bool for a field of two bits.
#include "TestRegisters.h"
#include "ral/Bits.h"

constexpr auto b = ral::Bits<test::Ctl> {}.set<test::Ctl::MODE>(true);
