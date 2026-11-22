// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Link-time hook gnd::timer::getTick() for the example1 tests, backed by testpsal::state()
// so that the module tests control the tick. CriticalSection and core_assert_hook come from the
// gnd test support (CriticalSectionMock.cpp, TestAssertHook.cpp).

#include "support/TestPsal.h"

namespace gnd::timer {
	Tick getTick() noexcept {
		return testpsal::state().tick;
	}
} // namespace gnd::timer
