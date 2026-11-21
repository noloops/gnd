// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_HIGHPRIOLOCK_h
#define PSAL_HIGHPRIOLOCK_h

#include <cstdint>

namespace psal {

	/// Locks the high-priority context (PendSV) for the lifetime of the object, e.g. while the low-priority context
	/// accesses data it shares with a high-priority module. A high-priority request in between waits and runs when
	/// the lock ends. Nesting is allowed.
	///
	/// Use it only in the low-priority context (main loop): the high-priority context cannot be interrupted by the
	/// low-priority one anyway. Driver interrupts keep running; against them only gnd::CriticalSection helps.
	///
	/// Nucleo-H533RE: BASEPRI at the priority of PendSV. BASEPRI is used for nothing else.
	class HighPrioLock final {
	public:
		HighPrioLock() noexcept;
		~HighPrioLock();

		// Not copyable or movable.
		HighPrioLock(HighPrioLock const&)            = delete;
		HighPrioLock& operator=(HighPrioLock const&) = delete;
		HighPrioLock(HighPrioLock&&)                 = delete;
		HighPrioLock& operator=(HighPrioLock&&)      = delete;

	private:
		std::uint32_t m_saved; // lock state before the constructor (platform-specific), restored by the destructor
	};
} // namespace psal

#endif // PSAL_HIGHPRIOLOCK_h
