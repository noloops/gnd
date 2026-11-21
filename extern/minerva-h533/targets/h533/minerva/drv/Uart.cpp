// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "minerva/drv/Uart.h"

#include "ral/Bits.h"

// Register access via the register access layer (ral-stm32h5, generated from the SVD file). The registers and their
// values: RM0481 Rev 5, 56.8 (USART registers). The FIFO is off (FIFOEN = 0 after reset), so the names of the
// fields without FIFO apply: RXNEIE, RXNE, TXE (the same bits as RXFNEIE, RXFNE, TXFNF).

namespace minerva::drv {

	namespace {
		using ral::Bits;
		using stm32::usart::Brr;
		using stm32::usart::Cr1;
		using stm32::usart::Icr;
		using stm32::usart::Isr;
		using stm32::usart::Rdr;
		using stm32::usart::Tdr;
	} // namespace

	void Uart::init(std::uint32_t const kernelClockHz, std::uint32_t const baudRate) noexcept {
		m_usart.CR1 = Bits<Cr1> {}.reg(); // disabled, 8 data bits, no parity, oversampling by 16
		m_usart.BRR = Bits<Brr> {}.set<Brr::BRR>((kernelClockHz + (baudRate / 2U)) / baudRate).reg(); // rounded
		m_usart.CR1 = Bits<Cr1>::create<Cr1::TE, Cr1::RE, Cr1::RXNEIE>().reg();
		m_usart.CR1 = Bits<Cr1> {m_usart.CR1}.set<Cr1::UE>().reg();
	}

	void Uart::write(char const* const pText) noexcept {
		char const* pChar {pText};
		while (*pChar != '\0') {
			while (!Bits<Isr> {m_usart.ISR}.any<Isr::TXE>()) {
				// wait until the transmit register is free
			}
			m_usart.TDR = Bits<Tdr> {}.set<Tdr::TDR>(static_cast<std::uint32_t>(static_cast<unsigned char>(*pChar))).reg();
			++pChar;
		}
	}

	void Uart::onInterrupt() noexcept {
		Bits<Isr> const status {m_usart.ISR};
		if (status.any<Isr::ORE>()) {
			m_usart.ICR = Bits<Icr>::create<Icr::ORECF>().reg(); // overflow: byte lost, acknowledge the error
		}
		if (status.any<Isr::RXNE>()) {
			constexpr std::uint32_t kDataBits {0xFFU}; // 8 data bits
			std::uint8_t const data {static_cast<std::uint8_t>(Bits<Rdr> {m_usart.RDR}.get<Rdr::RDR>() & kDataBits)};
			sendMsg(minerva::SerialRx {data});
		}
	}
} // namespace minerva::drv
