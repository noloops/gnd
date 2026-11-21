// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: 4 does not fit into the 2-bit field MODE; set<T, value>(), also outside a constant expression.
#include "TestRegisters.h"
#include "ral/Bits.h"

ral::Reg<test::Ctl> f() noexcept { return ral::Bits<test::Ctl> {}.set<test::Ctl::MODE, 4U>().reg(); }
