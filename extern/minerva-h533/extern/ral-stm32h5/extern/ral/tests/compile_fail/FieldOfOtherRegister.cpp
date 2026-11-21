// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: a field of another register in create().
#include "TestRegisters.h"
#include "ral/Bits.h"

constexpr auto b = ral::Bits<test::Ctl>::create<test::Ctl::A, test::Other::X>();
