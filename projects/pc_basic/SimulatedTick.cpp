// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "SimulatedTick.h"

// Implementation of gnd::timer::getTick() for this application (link-time polymorphism).
//
// On a Cortex-M, for example:
//
//     volatile std::uint32_t g_tick {0U};                       // incremented in the SysTick interrupt
//     extern "C" void SysTick_Handler() { ++g_tick; }
//     Tick getTick() noexcept { return g_tick; }                // 32-bit reads are atomic

namespace {
	gnd::timer::Tick& tickValue() noexcept {
		static gnd::timer::Tick tick {0U};
		return tick;
	}
} // namespace

namespace simulation {
	void advanceTick(gnd::timer::Tick const ticks) noexcept {
		tickValue() += ticks;
	}
} // namespace simulation

namespace gnd::timer {
	Tick getTick() noexcept {
		return tickValue();
	}
} // namespace gnd::timer
