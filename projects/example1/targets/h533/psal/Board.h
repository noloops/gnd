// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_H533_BOARD_h
#define PSAL_H533_BOARD_h

#include <cstdint>

#include "minerva/drv/ExtiInput.h"
#include "minerva/drv/OutputPin.h"
#include "minerva/drv/TickTimer.h"
#include "minerva/drv/Uart.h"

namespace psal::h533 {

	/// Nucleo-H533RE: clock, peripherals, and driver instances. Used only inside the PSAL.
	///
	/// | Function | Hardware                               |
	/// |----------|----------------------------------------|
	/// | Clock    | HSI 64 MHz / 2 = 32 MHz (SYSCLK, PCLK) |
	/// | LED      | LD2 green, PA5                         |
	/// | Button   | USER (B1), PC13, EXTI13, active high   |
	/// | Serial   | USART2, PA2 (TX) / PA3 (RX), AF7       |
	/// | Tick     | TIM2, update interrupt every ms        |
	class Board final {
	public:
		static constexpr std::uint32_t kCoreClockHz {32000000U};
		static constexpr std::uint32_t kBaudRate {115200U};

		// NVIC priority of PendSV (high-priority context): the lowest of all, so it only interrupts main().
		static constexpr std::uint32_t kPendSvPriority {15U};

		/// Initialize clock and peripherals; interrupts remain disabled in the NVIC for now.
		static void init() noexcept;

		/// Enable NVIC interrupts (after Application::start()).
		static void enableInterrupts() noexcept;

		[[nodiscard]] static minerva::drv::OutputPin& led() noexcept;
		[[nodiscard]] static minerva::drv::ExtiInput& button() noexcept;
		[[nodiscard]] static minerva::drv::Uart& serial() noexcept;
		[[nodiscard]] static minerva::drv::TickTimer& tickTimer() noexcept;

	private:
		static void initClock() noexcept;
		static void initPins() noexcept;
	};
} // namespace psal::h533

#endif // PSAL_H533_BOARD_h
