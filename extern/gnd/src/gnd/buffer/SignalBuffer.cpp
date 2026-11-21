// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "gnd/buffer/SignalBuffer.h"

#include "gnd/CriticalSection.h"

namespace gnd::buffer {

	bool SignalBuffer::push(config::ModuleId const receiver, config::SignalId const signal) noexcept {
		CriticalSection const lock {};

		bool const stored {m_count < m_capacity};
		if (stored) {
			// No modulo: the write index is at most one capacity behind the read index.
			std::size_t writeIndex {m_readIndex + m_count};
			if (writeIndex >= m_capacity) {
				writeIndex -= m_capacity;
			}
			m_pStorage[writeIndex] = SignalElement {receiver, signal};
			++m_count;
			m_idleGuard.setBusy();
		}

		std::size_t const level {stored ? m_count : (m_capacity + 1U)};
		if (level > m_peak) {
			m_peak = level;
		}
		return stored;
	}

	bool SignalBuffer::pop(SignalElement& element) noexcept {
		CriticalSection const lock {};

		bool const available {m_count > 0U};
		if (available) {
			element = m_pStorage[m_readIndex];
			++m_readIndex;
			if (m_readIndex == m_capacity) {
				m_readIndex = 0U;
			}
			--m_count;
			if (m_count == 0U) {
				m_idleGuard.setIdle();
			}
		}
		return available;
	}

	std::size_t SignalBuffer::used() const noexcept {
		CriticalSection const lock {};
		return m_count;
	}

	std::size_t SignalBuffer::takePeak() noexcept {
		CriticalSection const lock {};
		std::size_t const peak {m_peak};
		m_peak = m_count;
		return peak;
	}
} // namespace gnd::buffer
