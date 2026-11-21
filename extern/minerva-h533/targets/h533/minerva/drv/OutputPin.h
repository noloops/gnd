// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_DRV_OUTPUTPIN_h
#define MINERVA_DRV_OUTPUTPIN_h

#include <cstdint>

#include "periph/gpio/Gpio.h"

namespace minerva::drv {

	/// Digital output (push-pull), e.g. an LED. The GPIO port clock must already be enabled.
	class OutputPin final {
	public:
		/// @param port  GPIO port, e.g. board::gpioa()
		/// @param pin   0 to 15; a pin above 15 is an assert of ral at the first access
		OutputPin(volatile stm32::gpio::Gpio& port, std::uint32_t const pin) noexcept : m_port {port}, m_pin {pin} {}

		void init() noexcept;
		void set(bool on) noexcept;
		void toggle() noexcept;

		// Not copyable or movable.
		OutputPin(OutputPin const&)            = delete;
		OutputPin& operator=(OutputPin const&) = delete;
		OutputPin(OutputPin&&)                 = delete;
		OutputPin& operator=(OutputPin&&)      = delete;

	private:
		volatile stm32::gpio::Gpio& m_port;
		std::uint32_t const m_pin;
	};
} // namespace minerva::drv

#endif // MINERVA_DRV_OUTPUTPIN_h
