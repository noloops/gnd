// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_TIMER_TICK_h
#define GND_TIMER_TICK_h

#include <cstdint>

namespace gnd::timer {

	/// Time base of the timers: 1 tick = 1 ms. Wraps around modulo 2^32 (about 49.7 days);
	/// all calculations are overflow-safe (unsigned differences).
	using Tick = std::uint32_t;

	/// Current tick, monotonically increasing (modulo 2^32).
	/// Defined by the application (link-time hook), e.g. from a SysTick interrupt.
	Tick getTick() noexcept;
} // namespace gnd::timer

#endif // GND_TIMER_TICK_h
