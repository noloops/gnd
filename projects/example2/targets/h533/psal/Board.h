// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_H533_BOARD_h
#define PSAL_H533_BOARD_h

#include <cstdint>

#include "minerva/drv/I2cMaster.h"
#include "minerva/drv/TickTimer.h"
#include "minerva/drv/Uart.h"

namespace psal::h533 {

	/// Nucleo-H533RE with X-NUCLEO-IKS4A1: clock, peripherals, and driver instances. Used only inside the PSAL.
	///
	/// | Function | Hardware                                              |
	/// |----------|-------------------------------------------------------|
	/// | Clock    | HSI 64 MHz / 2 = 32 MHz (SYSCLK, PCLK)                |
	/// | Serial   | USART2, PA2 (TX) / PA3 (RX), AF7                      |
	/// | Sensors  | I2C1, PB6 (SCL, D15) / PB7 (SDA, D14), AF4, 400 kHz   |
	/// | Tick     | TIM2, update interrupt every ms                       |
	class Board final {
	public:
		static constexpr std::uint32_t kCoreClockHz {32000000U};
		static constexpr std::uint32_t kBaudRate {115200U};

		/// Initialize clock and peripherals; interrupts remain disabled in the NVIC for now.
		static void init() noexcept;

		/// Enable NVIC interrupts (after Application::start()).
		static void enableInterrupts() noexcept;

		[[nodiscard]] static minerva::drv::Uart& serial() noexcept;
		[[nodiscard]] static minerva::drv::TickTimer& tickTimer() noexcept;
		[[nodiscard]] static minerva::drv::I2cMaster& i2c1() noexcept;

	private:
		static void initClock() noexcept;
		static void initPins() noexcept;
	};
} // namespace psal::h533

#endif // PSAL_H533_BOARD_h
