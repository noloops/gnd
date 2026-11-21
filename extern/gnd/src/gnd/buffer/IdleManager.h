// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_BUFFER_IDLEMANAGER_h
#define GND_BUFFER_IDLEMANAGER_h

#include <cstdint>

namespace gnd::buffer {

	/// Busy flags of a group of buffers in one bit mask, e.g. all buffers of one context. Each buffer has an
	/// IdleGuard that takes one bit of its manager (see IdleGuard); the loop that empties the buffers asks
	/// areAllIdle() before it sleeps (__WFI()).
	///
	/// Only data: the IdleGuards maintain the mask. The manager must outlive its guards, e.g. as a member declared
	/// before the buffers.
	class IdleManager final {
	public:
		constexpr IdleManager() noexcept = default;
		~IdleManager() = default;

		/// true if no buffer of this manager holds anything.
		///
		/// Does not lock itself: call it inside a CriticalSection (which also acts as the compiler barrier, so the
		/// mask is read fresh), e.g. in the loop that sleeps directly before __WFI(). Otherwise a buffer may become
		/// busy between the check and acting on the result.
		[[nodiscard]] bool areAllIdle() const noexcept {
			return m_busy == 0U;
		}

		// Not copyable or movable.
		IdleManager(IdleManager const&)            = delete;
		IdleManager& operator=(IdleManager const&) = delete;
		IdleManager(IdleManager&&)                 = delete;
		IdleManager& operator=(IdleManager&&)      = delete;

	private:
		friend class IdleGuard;

		std::uint32_t m_present {0U}; // bits of all existing guards
		std::uint32_t m_busy {0U};    // bits of all busy guards
	};
} // namespace gnd::buffer

#endif // GND_BUFFER_IDLEMANAGER_h
