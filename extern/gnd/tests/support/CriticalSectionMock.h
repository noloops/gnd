// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef TESTS_SUPPORT_CRITICALSECTIONMOCK_h
#define TESTS_SUPPORT_CRITICALSECTIONMOCK_h

#include <cstdint>

namespace testsupport {
	/// Counters of the test implementation of gnd::CriticalSection (CriticalSectionMock.cpp).
	struct CriticalSectionStats final {
		std::uint32_t lockCount;
		std::uint32_t unlockCount;
		std::uint32_t depth;
	};

	CriticalSectionStats& criticalSectionStats() noexcept;
	void resetCriticalSectionStats() noexcept;
} // namespace testsupport

#endif // TESTS_SUPPORT_CRITICALSECTIONMOCK_h
