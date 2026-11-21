// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_DRV_UART_h
#define MINERVA_DRV_UART_h

#include <cstdint>

#include "config/ModuleId.h"
#include "minerva/Dispatcher.h"
#include "minerva/DriverMsgs.h"

#include "periph/usart/Usart.h"

namespace minerva::drv {

	/// Serial interface (USART), 8N1, oversampling by 16.
	///
	/// Receive via interrupt: each byte is sent as minerva::SerialRx.
	/// The receiver is set by UartFor; instances are created as UartFor<...>.
	/// Transmission is blocking (sufficient for short status lines; 115200 baud = about 87 us per character).
	/// The caller must configure the clock and pins (alternate function), as well as the NVIC interrupt.
	class Uart {
	public:
		explicit Uart(volatile stm32::usart::Usart& usart) noexcept : m_usart {usart} {}

		void init(std::uint32_t kernelClockHz, std::uint32_t baudRate) noexcept;

		/// Sends a null-terminated string (blocking).
		void write(char const* pText) noexcept;

		/// Call from the USART interrupt.
		void onInterrupt() noexcept;

		// Not copyable or movable.
		Uart(Uart const&)            = delete;
		Uart& operator=(Uart const&) = delete;
		Uart(Uart&&)                 = delete;
		Uart& operator=(Uart&&)      = delete;

	protected:
		~Uart() = default;

		/// Sends msg to the receiver; implemented by UartFor.
		virtual void sendMsg(minerva::SerialRx const& msg) noexcept = 0;

	private:
		volatile stm32::usart::Usart& m_usart;
	};

	/// Uart that sends to kReceiver; checks at compile time that kReceiver handles the messages.
	template <config::ModuleId kReceiver>
	class UartFor final : public Uart {
	public:
		using Uart::Uart;

	protected:
		void sendMsg(minerva::SerialRx const& msg) noexcept final {
			minerva::Dispatcher::sendMsg<kReceiver>(msg);
		}
	};
} // namespace minerva::drv

#endif // MINERVA_DRV_UART_h
