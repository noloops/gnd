// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_BUFFER_IDLEGUARD_h
#define GND_BUFFER_IDLEGUARD_h

#include <cstdint>

#include "gnd/buffer/IdleManager.h"

namespace gnd::buffer {

	/// Busy flag of one buffer: one bit in the mask of an IdleManager.
	///
	/// Each guard takes the lowest free bit of its manager (at most 32 per manager at the same time). Since all
	/// buffers are created in the same order at startup, a buffer always gets the same bit, which makes the busy mask
	/// easy to read in the debugger.
	///
	/// setBusy() and setIdle() are called by the owning buffer under its CriticalSection.
	class IdleGuard final {
	public:
		/// Takes a bit of the manager, which must outlive the guard; more than 32 guards per manager assert.
		explicit IdleGuard(IdleManager& manager) noexcept : m_manager {manager}, m_id {allocate(manager)} {}

		/// Frees the bit, also if the guard is busy.
		~IdleGuard();

		void setBusy() noexcept {
			m_manager.m_busy |= m_id;
		}

		void setIdle() noexcept {
			m_manager.m_busy &= ~m_id;
		}

		// Not copyable or movable.
		IdleGuard(IdleGuard const&)            = delete;
		IdleGuard& operator=(IdleGuard const&) = delete;
		IdleGuard(IdleGuard&&)                 = delete;
		IdleGuard& operator=(IdleGuard&&)      = delete;

	private:
		[[nodiscard]] static std::uint32_t allocate(IdleManager& manager) noexcept;

		IdleManager& m_manager;
		std::uint32_t const m_id; // 1, 2, 4 ... 0x8000'0000
	};
} // namespace gnd::buffer

#endif // GND_BUFFER_IDLEGUARD_h
