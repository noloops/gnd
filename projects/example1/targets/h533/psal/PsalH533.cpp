// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// PSAL for the Nucleo-H533RE: implementation of the PSAL interface and the link-time hooks of gnd.

#include <cstdint>

#include "gnd/CriticalSection.h"
#include "gnd/internal/AssertHandler.h"
#include "gnd/timer/Tick.h"

#include "psal/HighPrioLock.h"
#include "psal/Led.h"
#include "psal/SerialPort.h"

#include "psal/Board.h"

#include "app/AppAsserts.h"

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
	void Led::toggle() noexcept {
		h533::Board::led().toggle();
	}

	void SerialPort::write(char const* const pText) noexcept {
		h533::Board::serial().write(pText);
	}

	HighPrioLock::HighPrioLock() noexcept : m_saved {__get_BASEPRI()} {
		app::app_assert(__get_IPSR() == 0U, app::AppAssertId::HighPrioLockInInterrupt);
		// BASEPRI masks all exceptions with a priority value >= BASEPRI; only the upper __NVIC_PRIO_BITS bits count.
		static_assert(h533::Board::kPendSvPriority < (1U << __NVIC_PRIO_BITS), "PendSV priority out of range");
		constexpr std::uint32_t kHighPrioLockBasepri {h533::Board::kPendSvPriority << (8U - __NVIC_PRIO_BITS)};
		__set_BASEPRI_MAX(kHighPrioLockBasepri); // only raises the masking: nesting keeps the outer value
	}

	HighPrioLock::~HighPrioLock() {
		__set_BASEPRI(m_saved); // a pending PendSV runs now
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
