// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// PSAL for the Nucleo-H533RE: implementation of the PSAL interface and the link-time hooks of gnd.

#include <cstdint>

#include "gnd/CriticalSection.h"
#include "gnd/internal/AssertHandler.h"
#include "gnd/timer/Tick.h"

#include "psal/I2c1.h"
#include "psal/SerialPort.h"

#include "psal/Board.h"

#include "stm32h5xx.h"

// Core intrinsics of CMSIS (special registers BASEPRI, PRIMASK, IPSR); no memory-mapped register access.

namespace {
	struct CriticalSectionState final {
		std::uint32_t nesting;
		std::uint32_t savedPrimask;
	};

	// Modified only with interrupts disabled, therefore safe without atomics (single-core).
	CriticalSectionState g_criticalSection {0U, 0U};

	/// For the debugger: cause of the last assert.
	struct AssertInfo final {
		std::uint32_t scopeId;
		std::uint32_t arg;
	};

	AssertInfo volatile g_assertInfo {0U, 0U};
} // namespace

namespace psal {
	void SerialPort::write(char const* const pText) noexcept {
		h533::Board::serial().write(pText);
	}

	void I2c1::startTransfer(config::ModuleId const moduleId, std::uint8_t const address,
	                         std::uint8_t const* const pTx, std::size_t const txLength, std::uint8_t* const pRx,
	                         std::size_t const rxLength) noexcept {
		h533::Board::i2c1().startTransfer(moduleId, address, pTx, txLength, pRx, rxLength);
	}

	bool I2c1::isBusy() noexcept {
		return h533::Board::i2c1().isBusy();
	}

	I2c1::Result I2c1::result() noexcept {
		I2c1::Result result {I2c1::Result::Error};
		switch (h533::Board::i2c1().result()) {
			case minerva::drv::I2cMaster::Result::Ok:
				result = I2c1::Result::Ok;
				break;
			case minerva::drv::I2cMaster::Result::Nack:
				result = I2c1::Result::Nack;
				break;
			default:
				// BusError, ArbitrationLost, Timeout
				break;
		}
		return result;
	}
} // namespace psal

namespace gnd::timer {
	Tick getTick() noexcept {
		return psal::h533::Board::tickTimer().now();
	}
} // namespace gnd::timer

namespace gnd {
	CriticalSection::CriticalSection() noexcept {
		std::uint32_t const primask {__get_PRIMASK()};
		__disable_irq();
		if (g_criticalSection.nesting == 0U) {
			g_criticalSection.savedPrimask = primask;
		}
		++g_criticalSection.nesting;
	}

	CriticalSection::~CriticalSection() {
		--g_criticalSection.nesting;
		if (g_criticalSection.nesting == 0U) {
			__set_PRIMASK(g_criticalSection.savedPrimask);
		}
	}
} // namespace gnd

namespace gnd::internal {
	void core_assert_hook(config::ScopeId const scopeId, std::uint32_t const arg) noexcept {
		__disable_irq();
		g_assertInfo.scopeId = static_cast<std::uint32_t>(scopeId);
		g_assertInfo.arg = arg;
		while (true) {
			__NOP(); // stop here: the cause is in g_assertInfo
		}
	}
} // namespace gnd::internal
