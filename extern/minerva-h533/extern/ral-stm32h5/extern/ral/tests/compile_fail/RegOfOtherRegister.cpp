// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Must not compile: the value of another register assigned to a register.
#include "TestRegisters.h"
#include "ral/Bits.h"

void f(volatile ral::Reg<test::Ctl>* const p) {
	*p = ral::Bits<test::Other> {}.reg();
}
