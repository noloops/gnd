// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "gnd/CriticalSection.h"

// Implementation of CriticalSection for this application (link-time polymorphism).
//
// On the PC there are no interrupts, so it is empty here. On a Cortex-M (single-core), for example:
//
//     namespace {
//         std::uint32_t g_nesting {0U};
//         std::uint32_t g_savedPrimask {0U};
//     }
//
//     CriticalSection::CriticalSection() noexcept {
//         std::uint32_t const primask {__get_PRIMASK()};
//         __disable_irq();
//         if (g_nesting == 0U) {
//             g_savedPrimask = primask;
//         }
//         ++g_nesting;
//     }
//
//     CriticalSection::~CriticalSection() {
//         --g_nesting;
//         if (g_nesting == 0U) {
//             __set_PRIMASK(g_savedPrimask);
//         }
//     }
//
// The counter is modified only with interrupts disabled and is therefore safe without atomics.

namespace gnd {
	CriticalSection::CriticalSection() noexcept { // NOLINT(modernize-use-equals-default): PC without interrupts
	}

	CriticalSection::~CriticalSection() { // NOLINT(modernize-use-equals-default): PC without interrupts
	}
} // namespace gnd
