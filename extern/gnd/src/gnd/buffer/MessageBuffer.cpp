// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "gnd/buffer/MessageBuffer.h"

#include <type_traits>

#include "gnd/CriticalSection.h"
#include "gnd/GndAsserts.h"
#include "gnd/internal/CopyBytes.h"

namespace gnd::buffer {

	namespace {
		static_assert(sizeof(config::ModuleId) == sizeof(std::uint16_t), "config::ModuleId must be 16 bit");

		struct RecordHeader final {
			config::ModuleId receiver;
			TypeId typeId;
			std::uint16_t size;
		};
		static_assert(std::is_trivially_copyable_v<RecordHeader>, "header must be trivially copyable");
		static_assert(std::is_standard_layout_v<RecordHeader>, "header must be standard layout");

		/// Records always start at an address suitable for the header.
		constexpr std::size_t alignUp(std::size_t const value) noexcept {
			constexpr std::size_t kAlignment {alignof(RecordHeader)};
			return ((value + (kAlignment - 1U)) / kAlignment) * kAlignment;
		}
		static_assert(alignUp(sizeof(RecordHeader)) == sizeof(RecordHeader),
		              "header size must be a multiple of its alignment");
	} // namespace

	bool MessageBuffer::push(RawMsg const& rawMsg) noexcept {
		std::size_t const size {rawMsg.size};
		std::size_t const recordSize {sizeof(RecordHeader) + alignUp(size)};

		// A message that would not fit even in empty storage is a configuration error.
		gnd_assert(recordSize <= m_capacity, GndAssertId::BufferMessageTooLarge);

		CriticalSection const lock {};

		bool stored {true};
		std::size_t writeOffset {0U};
		if (m_bEnd > 0U) {
			// Region B is active: only write between the end of B and the start of A (FIFO).
			if (recordSize <= (m_aStart - m_bEnd)) {
				writeOffset = m_bEnd;
				m_bEnd += recordSize;
			} else {
				stored = false;
			}
		} else if (recordSize <= (m_capacity - m_aEnd)) {
			writeOffset = m_aEnd;
			m_aEnd += recordSize;
		} else if (recordSize <= m_aStart) {
			// No more space at the end of A: open region B at the beginning of storage.
			writeOffset = 0U;
			m_bEnd = recordSize;
		} else {
			stored = false;
		}

		if (stored) {
			RecordHeader const header {rawMsg.receiver, rawMsg.typeId, rawMsg.size};
			internal::CopyBytes::copyBytes(&m_pStorage[writeOffset], &header, sizeof(RecordHeader));
			internal::CopyBytes::copyBytes(&m_pStorage[writeOffset + sizeof(RecordHeader)], rawMsg.pData, size);
			m_idleGuard.setBusy();
		}

		std::size_t const level {stored ? usedUnlocked() : (m_capacity + 1U)};
		if (level > m_peak) {
			m_peak = level;
		}
		return stored;
	}

	bool MessageBuffer::peek(RawMsg& rawMsg) noexcept {
		CriticalSection const lock {};

		bool const available {m_aStart != m_aEnd};
		if (available) {
			RecordHeader header {config::ModuleId {}, TypeId {}, 0U};
			internal::CopyBytes::copyBytes(&header, &m_pStorage[m_aStart], sizeof(RecordHeader));
			rawMsg.receiver = header.receiver;
			rawMsg.typeId = header.typeId;
			rawMsg.size = header.size;
			rawMsg.pData = &m_pStorage[m_aStart + sizeof(RecordHeader)];
			m_peekedSize = sizeof(RecordHeader) + alignUp(header.size);
		}
		return available;
	}

	void MessageBuffer::release() noexcept {
		CriticalSection const lock {};

		gnd_assert(m_peekedSize > 0U, GndAssertId::BufferReleaseWithoutPeek);
		m_aStart += m_peekedSize;
		m_peekedSize = 0U;
		if (m_aStart == m_aEnd) {
			// A is empty: B (if active) becomes A; otherwise A starts at the beginning again.
			m_aStart = 0U;
			m_aEnd = m_bEnd;
			m_bEnd = 0U;
		}
		if (usedUnlocked() == 0U) {
			m_idleGuard.setIdle();
		}
	}

	std::size_t MessageBuffer::used() const noexcept {
		CriticalSection const lock {};
		return usedUnlocked();
	}

	std::size_t MessageBuffer::takePeak() noexcept {
		CriticalSection const lock {};
		std::size_t const peak {m_peak};
		m_peak = usedUnlocked();
		return peak;
	}

	std::size_t MessageBuffer::usedUnlocked() const noexcept {
		return (m_aEnd - m_aStart) + m_bEnd;
	}
} // namespace gnd::buffer
