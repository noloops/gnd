// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "minerva/drv/OutputPin.h"

#include "ral/Bits.h"

// Register access via the register access layer (ral-stm32h5, generated from the SVD file). The registers and their
// values: RM0481 Rev 5, 13.4 (GPIO registers).

namespace minerva::drv {

	namespace {
		using ral::Bits;
		using stm32::gpio::Bsrr;
		using stm32::gpio::Moder;
		using stm32::gpio::Odr;
		using stm32::gpio::Ospeedr;
		using stm32::gpio::Otyper;
		using stm32::gpio::Pupdr;

		constexpr std::uint32_t kModeOutput {1U};  // MODER: 01 general purpose output
		constexpr std::uint32_t kSpeedLow {0U};    // OSPEEDR: 00 low speed
		constexpr std::uint32_t kNoPull {0U};      // PUPDR: 00 no pull-up, no pull-down
	} // namespace

	void OutputPin::init() noexcept {
		set(false); // low before the pin becomes an output
		m_port.OTYPER = Bits<Otyper> {m_port.OTYPER}.at<Otyper::OT_0_15>(m_pin).clear().reg(); // push-pull
		m_port.OSPEEDR = Bits<Ospeedr> {m_port.OSPEEDR}.at<Ospeedr::OSPEED_0_15>(m_pin).set(kSpeedLow).reg();
		m_port.PUPDR = Bits<Pupdr> {m_port.PUPDR}.at<Pupdr::PUPD_0_15>(m_pin).set(kNoPull).reg();
		m_port.MODER = Bits<Moder> {m_port.MODER}.at<Moder::MODE_0_15>(m_pin).set(kModeOutput).reg();
	}

	void OutputPin::set(bool const on) noexcept {
		// BSRR: writing 1 sets (BS) or resets (BR) the pin, the other pins are not changed.
		if (on) {
			m_port.BSRR = Bits<Bsrr> {}.at<Bsrr::BS_0_15>(m_pin).set().reg();
		} else {
			m_port.BSRR = Bits<Bsrr> {}.at<Bsrr::BR_0_15>(m_pin).set().reg();
		}
	}

	void OutputPin::toggle() noexcept {
		set(!Bits<Odr> {m_port.ODR}.at<Odr::OD_0_15>(m_pin).any());
	}
} // namespace minerva::drv
