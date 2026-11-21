// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "support/TickMock.h"

namespace {
	gnd::timer::Tick& tickValue() noexcept {
		static gnd::timer::Tick tick {0U};
		return tick;
	}
} // namespace

namespace testsupport {
	void setTick(gnd::timer::Tick const tick) noexcept {
		tickValue() = tick;
	}

	void advanceTick(gnd::timer::Tick const ticks) noexcept {
		tickValue() += ticks; // modulo 2^32
	}
} // namespace testsupport

namespace gnd::timer {
	Tick getTick() noexcept {
		return tickValue();
	}
} // namespace gnd::timer
