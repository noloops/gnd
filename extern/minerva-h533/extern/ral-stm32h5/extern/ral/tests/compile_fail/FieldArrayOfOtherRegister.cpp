// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: a field array of another register.
#include "TestRegisters.h"
#include "ral/Bits.h"

ral::Bits<test::Mode> f(std::uint32_t const pin) noexcept { return ral::Bits<test::Mode> {}.at<test::Set::BS_0_3>(pin).set(); }
