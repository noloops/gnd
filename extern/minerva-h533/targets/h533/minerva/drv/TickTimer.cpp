// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "minerva/drv/TickTimer.h"

#include "ral/Bits.h"

// Register access via the register access layer (ral-stm32h5, generated from the SVD file). The registers and their
// values: RM0481 Rev 5, 44.5 (TIM2/TIM3/TIM4/TIM5 registers).

namespace minerva::drv {

	namespace {
		using ral::Bits;
		using stm32::tim2::Arr;
		using stm32::tim2::Cr1;
		using stm32::tim2::Dier;
		using stm32::tim2::Egr;
		using stm32::tim2::Psc;
		using stm32::tim2::Sr;

		/// SR is rc_w0: writing 0 clears a flag, writing 1 leaves it. All bits 1 except UIF clears only UIF.
		[[nodiscard]] Bits<Sr> clearUpdateFlag() noexcept {
			return ~Bits<Sr>::create<Sr::UIF>();
		}
	} // namespace

	void TickTimer::init(std::uint32_t const timerClockHz) noexcept {
		// Stopped, counting up (DIR = 0, CMS = 00: edge-aligned), without auto-reload preload (ARPE = 0).
		m_timer.CR1 = Bits<Cr1> {m_timer.CR1}.clear<Cr1::CEN, Cr1::DIR, Cr1::ARPE>().set<Cr1::CMS, 0U>().reg();
		m_timer.PSC = Bits<Psc> {}.set<Psc::PSC, 0U>().reg();
		constexpr std::uint32_t kTickFrequencyHz {1000U};
		m_timer.ARR = Bits<Arr> {}.set<Arr::ARR>((timerClockHz / kTickFrequencyHz) - 1U).reg();
		m_timer.EGR = Bits<Egr>::create<Egr::UG>().reg(); // load prescaler and ARR immediately, reset CNT
		m_timer.SR = clearUpdateFlag().reg();             // discard the flag set by the forced update above
		m_timer.DIER = Bits<Dier> {m_timer.DIER}.set<Dier::UIE>().reg();
		m_timer.CR1 = Bits<Cr1> {m_timer.CR1}.set<Cr1::CEN>().reg();
	}

	std::uint32_t TickTimer::now() const noexcept {
		return m_tick;
	}

	void TickTimer::onInterrupt() noexcept {
		m_timer.SR = clearUpdateFlag().reg();
		++m_tick;
	}
} // namespace minerva::drv
