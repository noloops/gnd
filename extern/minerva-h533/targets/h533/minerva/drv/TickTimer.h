// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_DRV_TICKTIMER_h
#define MINERVA_DRV_TICKTIMER_h

#include <cstdint>

#include "periph/tim2/Tim2.h"

namespace minerva::drv {

	/// 1 ms tick from a 32-bit timer (TIM2 or TIM5): the counter counts up with the timer clock and wraps around every
	/// millisecond (auto-reload); the update interrupt increments the tick, which wraps around after 2^32 ms
	/// (matching gnd::timer::Tick). The interrupt every millisecond also wakes from __WFI().
	/// The caller must configure the timer clock and the NVIC interrupt.
	class TickTimer final {
	public:
		explicit TickTimer(volatile stm32::tim2::Tim2& timer) noexcept : m_timer {timer} {}

		void init(std::uint32_t timerClockHz) noexcept;

		/// Current tick in milliseconds. Incremented in the interrupt, so time freezes at breakpoints.
		[[nodiscard]] std::uint32_t now() const noexcept;

		/// Call from the timer interrupt: acknowledges it and increments the tick counter.
		void onInterrupt() noexcept;

		// Not copyable or movable.
		TickTimer(TickTimer const&)            = delete;
		TickTimer& operator=(TickTimer const&) = delete;
		TickTimer(TickTimer&&)                 = delete;
		TickTimer& operator=(TickTimer&&)      = delete;

	private:
		volatile stm32::tim2::Tim2& m_timer;
		// Written only in the timer interrupt, read from the main context.
		// A 32-bit aligned read on Cortex-M is atomic, so no critical section is needed.
		volatile std::uint32_t m_tick {0U};
	};
} // namespace minerva::drv

#endif // MINERVA_DRV_TICKTIMER_h
