// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: an operator between values of different registers.
#include "TestRegisters.h"
#include "ral/Bits.h"

constexpr auto b = ral::Bits<test::Ctl> {} | ral::Bits<test::Other> {};
