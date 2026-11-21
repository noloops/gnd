// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_BUFFER_SIGNALBUFFER_h
#define GND_BUFFER_SIGNALBUFFER_h

#include <array>
#include <cstddef>

#include "gnd/buffer/IdleGuard.h"
#include "gnd/buffer/IdleManager.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace gnd::buffer {

	/// A buffered signal: receiver and signal, with no additional payload.
	struct SignalElement final {
		config::ModuleId receiver {};
		config::SignalId signal {};
	};

	/// Ring buffer for signals (multiple producers, one consumer), the counterpart to MessageBuffer without payload.
	///
	/// Since all elements have the same size, there is no fragmentation. The consumer removes the oldest element
	/// with pop().
	///
	/// All operations run under gnd::CriticalSection. Storage is provided externally and
	/// must outlive the buffer.
	///
	/// The buffer reports to its IdleManager whether it contains signals (see IdleManager::areAllIdle()).
	///
	/// Fill level: capacity(), used() and takePeak() are in signals (same interface as MessageBuffer).
	class SignalBuffer final {
	public:
		/// The buffer takes a bit of idleManager, which must outlive the buffer.
		template <std::size_t N>
		SignalBuffer(std::array<SignalElement, N>& storage, IdleManager& idleManager) noexcept
		    : m_pStorage {storage.data()}, m_capacity {N}, m_idleGuard {idleManager} {
			static_assert(N > 0U, "storage must hold at least one signal");
		}

		/// Stores a signal.
		/// @return false if the buffer is full (signal not stored; takePeak() then returns capacity() + 1)
		[[nodiscard]] bool push(config::ModuleId receiver, config::SignalId signal) noexcept;

		/// Removes the oldest signal.
		/// @return false if the buffer is empty (element then remains unchanged)
		[[nodiscard]] bool pop(SignalElement& element) noexcept;

		[[nodiscard]] std::size_t capacity() const noexcept {
			return m_capacity;
		}

		/// Current fill level.
		[[nodiscard]] std::size_t used() const noexcept;

		/// Highest fill level since construction or the last takePeak(); capacity() + 1 after an overflow.
		/// Then starts a new measurement from the current fill level (one lock: no push() in between is lost).
		[[nodiscard]] std::size_t takePeak() noexcept;

		// Not copyable or movable.
		SignalBuffer(SignalBuffer const&)            = delete;
		SignalBuffer& operator=(SignalBuffer const&) = delete;
		SignalBuffer(SignalBuffer&&)                 = delete;
		SignalBuffer& operator=(SignalBuffer&&)      = delete;

	private:
		SignalElement* const m_pStorage;
		std::size_t const m_capacity;
		IdleGuard m_idleGuard;
		std::size_t m_peak {0U};

		std::size_t m_readIndex {0U};
		std::size_t m_count {0U};
	};
} // namespace gnd::buffer

#endif // GND_BUFFER_SIGNALBUFFER_h
