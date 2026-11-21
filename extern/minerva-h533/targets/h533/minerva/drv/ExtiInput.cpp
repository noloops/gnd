// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "minerva/drv/ExtiInput.h"

#include "ral/Bits.h"

// Register access via the register access layer (ral-stm32h5, generated from the SVD file). The registers and their
// values: RM0481 Rev 5, 13.4 (GPIO registers) and 18.7 (EXTI registers).

namespace minerva::drv {

	namespace {
		using ral::Bits;
		using stm32::exti::Fpr1;
		using stm32::exti::Ftsr1;
		using stm32::exti::Imr1;
		using stm32::exti::Rpr1;
		using stm32::exti::Rtsr1;
		using stm32::gpio::Idr;
		using stm32::gpio::Moder;
		using stm32::gpio::Pupdr;

		constexpr std::uint32_t kModeInput {0U}; // MODER: 00 input
		constexpr std::uint32_t kNoPull {0U};    // PUPDR: 00 no pull-up, no pull-down
	} // namespace

	void ExtiInput::init() noexcept {
		volatile stm32::gpio::Gpio& port {m_config.port};
		std::uint32_t const line {m_config.pin};
		port.PUPDR = Bits<Pupdr> {port.PUPDR}.at<Pupdr::PUPD_0_15>(line).set(kNoPull).reg();
		port.MODER = Bits<Moder> {port.MODER}.at<Moder::MODE_0_15>(line).set(kModeInput).reg();

		m_exti.RTSR1 = Bits<Rtsr1> {m_exti.RTSR1}.at<Rtsr1::RT_0_16>(line).set().reg(); // rising edge
		m_exti.FTSR1 = Bits<Ftsr1> {m_exti.FTSR1}.at<Ftsr1::FT_0_16>(line).set().reg(); // falling edge
		clearFlags();
		m_exti.IMR1 = Bits<Imr1> {m_exti.IMR1}.at<Imr1::IM_0_31>(line).set().reg(); // interrupt enabled
	}

	void ExtiInput::onInterrupt() noexcept {
		clearFlags();
		sendMsg(minerva::InputChanged {m_config.inputIndex, isActive()});
	}

	bool ExtiInput::isActive() const noexcept {
		return Bits<Idr> {m_config.port.IDR}.at<Idr::ID_0_15>(m_config.pin).any();
	}

	void ExtiInput::clearFlags() noexcept {
		// RPR1 and FPR1 are rc_w1: writing 1 clears the flag of the line, writing 0 leaves the other lines.
		m_exti.RPR1 = Bits<Rpr1> {}.at<Rpr1::RPIF_0_16>(m_config.pin).set().reg();
		m_exti.FPR1 = Bits<Fpr1> {}.at<Fpr1::FPIF_0_16>(m_config.pin).set().reg();
	}
} // namespace minerva::drv
