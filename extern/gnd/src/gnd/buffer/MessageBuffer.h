// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_BUFFER_MESSAGEBUFFER_h
#define GND_BUFFER_MESSAGEBUFFER_h

#include <array>
#include <cstddef>
#include <cstdint>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleGuard.h"
#include "gnd/buffer/IdleManager.h"

namespace gnd::buffer {

	/// Bipartite buffer for messages (multiple producers, one consumer).
	///
	/// Each message is stored contiguously together with an internal header (receiver, TypeId, size).
	/// The buffer does not know any message types: push() takes a RawMsg (created with makeRawMsg()
	/// or from another buffer), peek() returns a RawMsg that points into the buffer and is
	/// released with release() after processing.
	///
	/// All operations run under gnd::CriticalSection. Storage is provided externally and
	/// must outlive the buffer.
	///
	/// The buffer reports to its IdleManager whether it contains messages (see IdleManager::areAllIdle()).
	///
	/// Fill level: capacity(), used() and takePeak() are in bytes (including the internal header and padding).
	class MessageBuffer final {
	public:
		// Largest storage size (64 KiB).
		static constexpr std::size_t kMaxCapacity {65536U};

		/// A message that would not fit even in empty storage triggers an assert in push().
		/// The buffer takes a bit of idleManager, which must outlive the buffer.
		template <std::size_t N>
		MessageBuffer(std::array<std::uint8_t, N>& storage, IdleManager& idleManager) noexcept
		    : m_pStorage {storage.data()}, m_capacity {N}, m_idleGuard {idleManager} {
			static_assert(N <= kMaxCapacity, "storage too large");
		}

		/// Copies the message into the buffer.
		/// @return false if the buffer is full (message not stored; takePeak() then returns capacity() + 1)
		[[nodiscard]] bool push(RawMsg const& rawMsg) noexcept;

		/// Returns the oldest message without releasing it; rawMsg.pData points into the buffer.
		/// Repeated calls return the same message.
		/// @return false if the buffer is empty
		[[nodiscard]] bool peek(RawMsg& rawMsg) noexcept;

		/// Releases the message obtained with peek(). Without a previous successful peek() -> assert.
		void release() noexcept;

		[[nodiscard]] std::size_t capacity() const noexcept {
			return m_capacity;
		}

		/// Current fill level.
		[[nodiscard]] std::size_t used() const noexcept;

		/// Highest fill level since construction or the last takePeak(); capacity() + 1 after an overflow.
		/// Then starts a new measurement from the current fill level (one lock: no push() in between is lost).
		[[nodiscard]] std::size_t takePeak() noexcept;

		// Not copyable or movable.
		MessageBuffer(MessageBuffer const&)            = delete;
		MessageBuffer& operator=(MessageBuffer const&) = delete;
		MessageBuffer(MessageBuffer&&)                 = delete;
		MessageBuffer& operator=(MessageBuffer&&)      = delete;

	private:
		[[nodiscard]] std::size_t usedUnlocked() const noexcept;

		std::uint8_t* const m_pStorage;
		std::size_t const m_capacity;
		IdleGuard m_idleGuard;
		std::size_t m_peak {0U};

		// Region A: [m_aStart, m_aEnd), region B: [0, m_bEnd). B is active when m_bEnd > 0.
		std::size_t m_aStart {0U};
		std::size_t m_aEnd {0U};
		std::size_t m_bEnd {0U};
		// Size of the peeked record; 0 = no message peeked.
		std::size_t m_peekedSize {0U};
	};
} // namespace gnd::buffer

#endif // GND_BUFFER_MESSAGEBUFFER_h
