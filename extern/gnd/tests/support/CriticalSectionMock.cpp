// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "support/CriticalSectionMock.h"

#include "gnd/CriticalSection.h"

namespace testsupport {
	CriticalSectionStats& criticalSectionStats() noexcept {
		static CriticalSectionStats stats {0U, 0U, 0U};
		return stats;
	}

	void resetCriticalSectionStats() noexcept {
		criticalSectionStats() = CriticalSectionStats {0U, 0U, 0U};
	}
} // namespace testsupport

namespace gnd {
	// Test implementation: counts locking/unlocking and the current nesting depth.
	CriticalSection::CriticalSection() noexcept {
		testsupport::CriticalSectionStats& stats {testsupport::criticalSectionStats()};
		++stats.lockCount;
		++stats.depth;
	}

	CriticalSection::~CriticalSection() {
		testsupport::CriticalSectionStats& stats {testsupport::criticalSectionStats()};
		--stats.depth;
		++stats.unlockCount;
	}
} // namespace gnd
