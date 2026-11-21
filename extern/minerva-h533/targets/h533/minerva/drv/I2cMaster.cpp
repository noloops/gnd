// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "minerva/drv/I2cMaster.h"

#include "minerva/Dispatcher.h"
#include "ral/Bits.h"

#include "stm32h5xx.h" // CMSIS core: __DMB()

// Register access via the register access layer (ral-stm32h5, generated from the SVD file). The registers and their
// values: RM0481 Rev 5, chapter 53 (I2C registers).

namespace minerva::drv {

	namespace {
		using ral::Bits;
		using stm32::i2c::Cr1;
		using stm32::i2c::Cr2;
		using stm32::i2c::Icr;
		using stm32::i2c::Isr;
		using stm32::i2c::Rxdr;
		using stm32::i2c::Timeoutr;
		using stm32::i2c::Timingr;
		using stm32::i2c::Txdr;
	} // namespace

	void I2cMaster::init(Timing const& timing, std::uint32_t const clockTimeout) noexcept {
		// PE = 0: TIMINGR and TIMEOUTR may only be written while the peripheral is disabled.
		m_i2c.CR1 = Bits<Cr1> {}.reg();
		m_i2c.TIMINGR = Bits<Timingr> {}
		                    .set<Timingr::PRESC>(timing.presc)
		                    .set<Timingr::SCLDEL>(timing.scldel)
		                    .set<Timingr::SDADEL>(timing.sdadel)
		                    .set<Timingr::SCLH>(timing.sclh)
		                    .set<Timingr::SCLL>(timing.scll)
		                    .reg();
		m_i2c.TIMEOUTR = Bits<Timeoutr> {}.reg();
		if (clockTimeout != 0U) {
			Bits<Timeoutr> const timeout {Bits<Timeoutr> {}.set<Timeoutr::TIMEOUTA>(clockTimeout)};
			m_i2c.TIMEOUTR = timeout.reg(); // TIMEOUTA only while TIMOUTEN = 0
			m_i2c.TIMEOUTR = timeout.set<Timeoutr::TIMOUTEN>().reg();
		}
		// Analog filter on (ANFOFF = 0).
		m_i2c.CR1 = Bits<Cr1>::create<Cr1::TXIE, Cr1::RXIE, Cr1::NACKIE, Cr1::STOPIE, Cr1::TCIE, Cr1::ERRIE>().reg();
		m_i2c.CR1 = Bits<Cr1> {m_i2c.CR1}.set<Cr1::PE>().reg();
	}

	void I2cMaster::startTransfer(config::ModuleId const receiver, std::uint8_t const address,
	                              std::uint8_t const* const pTx, std::size_t const txLength, std::uint8_t* const pRx,
	                              std::size_t const rxLength) noexcept {
		m_receiver = receiver;
		m_address = address;
		m_pTx = pTx;
		m_txLength = txLength;
		m_txIndex = 0U;
		m_pRx = pRx;
		m_rxLength = rxLength;
		m_rxIndex = 0U;
		m_result = Result::Ok;
		m_busy = true;
		__DMB(); // all members are written before the interrupts can use them

		if (txLength > 0U) {
			startPart(false, txLength, rxLength == 0U); // without AUTOEND, TC follows for the repeated start
		} else {
			startPart(true, rxLength, true);
		}
	}

	void I2cMaster::onEventInterrupt() noexcept {
		Bits<Isr> const status {m_i2c.ISR};

		if (status.any<Isr::NACKF>()) {
			// The hardware sends STOP by itself; the transfer ends at STOPF.
			m_i2c.ICR = Bits<Icr>::create<Icr::NACKCF>().reg();
			m_result = Result::Nack;
		}
		if (status.any<Isr::TXIS>()) {
			// The hardware asks for exactly txLength bytes; the check only protects the buffer.
			std::uint8_t const data {(m_txIndex < m_txLength) ? m_pTx[m_txIndex] : static_cast<std::uint8_t>(0U)};
			m_i2c.TXDR = Bits<Txdr> {}.set<Txdr::TXDATA>(data).reg();
			++m_txIndex;
		}
		if (status.any<Isr::RXNE>()) {
			std::uint8_t const data {static_cast<std::uint8_t>(Bits<Rxdr> {m_i2c.RXDR}.get<Rxdr::RXDATA>())};
			if (m_rxIndex < m_rxLength) {
				m_pRx[m_rxIndex] = data;
			}
			++m_rxIndex;
		}
		if (status.any<Isr::TC>()) {
			startPart(true, m_rxLength, true); // write part done: repeated start for the read part (clears TC)
		}
		if (status.any<Isr::STOPF>()) {
			m_i2c.ICR = Bits<Icr>::create<Icr::STOPCF>().reg();
			m_i2c.ISR = Bits<Isr>::create<Isr::TXE>().reg(); // flush TXDR, in case a byte is left after a NACK
			if (m_busy) {
				finish(m_result);
			}
		}
	}

	void I2cMaster::onErrorInterrupt() noexcept {
		Bits<Isr> const status {m_i2c.ISR};
		Result result {Result::BusError};
		if (status.any<Isr::ARLO>()) {
			result = Result::ArbitrationLost;
		} else if (status.any<Isr::TIMEOUT>()) {
			result = Result::Timeout;
		} else {
			// BERR (or OVR, which does not occur in master mode)
		}
		m_i2c.ICR = Bits<Icr>::create<Icr::BERRCF, Icr::ARLOCF, Icr::OVRCF, Icr::TIMOUTCF>().reg();
		resetPeripheral(); // aborts the transfer and releases SCL and SDA; no STOPF follows
		if (m_busy) {
			finish(result);
		}
	}

	void I2cMaster::startPart(bool const read, std::size_t const length, bool const autoEnd) noexcept {
		// SADD: the 7-bit address in bits 7:1 (bits 9:8 and 0 are ignored with 7-bit addresses).
		m_i2c.CR2 = Bits<Cr2> {}
		                .set<Cr2::SADD>(static_cast<std::uint32_t>(m_address) << 1U)
		                .set<Cr2::NBYTES>(static_cast<std::uint32_t>(length))
		                .set<Cr2::RD_WRN>(read)
		                .set<Cr2::AUTOEND>(autoEnd)
		                .set<Cr2::START>()
		                .reg();
	}

	void I2cMaster::resetPeripheral() noexcept {
		// Software reset (reference manual): PE = 0, wait until PE reads 0 (at least 3 APB cycles), PE = 1.
		m_i2c.CR1 = Bits<Cr1> {m_i2c.CR1}.clear<Cr1::PE>().reg();
		while (Bits<Cr1> {m_i2c.CR1}.any<Cr1::PE>()) {
		}
		m_i2c.CR1 = Bits<Cr1> {m_i2c.CR1}.set<Cr1::PE>().reg();
	}

	void I2cMaster::finish(Result const result) noexcept {
		m_result = result;
		m_busy = false;
		minerva::Dispatcher::sendSignal(m_receiver, m_doneSignal);
	}
} // namespace minerva::drv
