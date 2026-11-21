// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_UNIQUEENUMQUEUE_h
#define MINERVA_UNIQUEENUMQUEUE_h

#include <array>
#include <cstdint>
#include <type_traits>

namespace minerva {

	/// FIFO queue for a fixed set of enum values, each queued at most once.
	///
	/// - Only the values listed in the template parameter pack are accepted (1 to 32 values; membership is
	///   tracked in a 32-bit mask).
	/// - Pushing a value that is already queued leaves the queue unchanged (and still reports success).
	/// - Values are popped in the order of their first push.
	///
	/// Because every allowed value is queued at most once, the queue can never overflow. Its capacity is exactly
	/// sizeof...(kAllowedValues); no extra slot is needed because the fill level is a separate counter.
	///
	/// Not thread-safe: the caller must synchronize concurrent access.
	template <typename E, E... kAllowedValues>
	class UniqueEnumQueue final {
		static_assert(std::is_enum_v<E>, "E must be an enumeration type");
		static_assert(sizeof...(kAllowedValues) > 0U, "at least one allowed value is required");
		static_assert(sizeof...(kAllowedValues) <= 32U, "at most 32 allowed values (bit mask)");

	public:
		constexpr UniqueEnumQueue() noexcept {
			// Here and not in the class body: inside a member function body the class is complete, so the
			// member function may be evaluated.
			static_assert(hasUniqueValues(), "allowed values must be unique");
		}

		/// @return false if the value is not allowed; true otherwise, also if it was already queued
		///         (queue unchanged)
		[[nodiscard]] bool push(E const value) noexcept {
			std::uint32_t slot {0U};
			while ((slot < kCapacity) && (kAllowed[slot] != value)) {
				++slot;
			}

			bool const allowed {slot < kCapacity};
			if (allowed) {
				std::uint32_t const mask {bit(slot)};
				if ((m_queued & mask) == 0U) {
					// Not queued, so m_count < kCapacity: the ring cannot overflow.
					m_ring[(m_head + m_count) % kCapacity] = static_cast<std::uint8_t>(slot); // slot < 32
					m_queued |= mask;
					++m_count;
				}
			}
			return allowed;
		}

		/// Removes the oldest value.
		/// @return false if the queue is empty (value then remains unchanged)
		[[nodiscard]] bool pop(E& value) noexcept {
			bool const available {m_count > 0U};
			if (available) {
				std::uint32_t const slot {m_ring[m_head]};
				m_queued &= ~bit(slot);
				m_head = (m_head + 1U) % kCapacity;
				--m_count;
				value = kAllowed[slot];
			}
			return available;
		}

		[[nodiscard]] bool isEmpty() const noexcept {
			return m_count == 0U;
		}

		/// Discards all queued values.
		void clear() noexcept {
			m_queued = 0U;
			m_head = 0U;
			m_count = 0U;
		}

	private:
		static constexpr std::uint32_t kCapacity {static_cast<std::uint32_t>(sizeof...(kAllowedValues))};
		static constexpr std::array<E, kCapacity> kAllowed {{kAllowedValues...}};

		/// true if no value appears twice in the allowed list.
		static constexpr bool hasUniqueValues() noexcept {
			bool unique {true};
			for (std::uint32_t i {0U}; i < kCapacity; ++i) {
				for (std::uint32_t j {i + 1U}; j < kCapacity; ++j) {
					if (kAllowed[i] == kAllowed[j]) {
						unique = false;
					}
				}
			}
			return unique;
		}

		/// Bit mask for a slot (slot < kCapacity <= 32, so the shift is always valid).
		static constexpr std::uint32_t bit(std::uint32_t const slot) noexcept {
			return static_cast<std::uint32_t>(1U) << slot;
		}

		std::array<std::uint8_t, kCapacity> m_ring {}; // indices into kAllowed, in FIFO order
		std::uint32_t m_queued {0U};                   // bit i set: kAllowed[i] is in m_ring
		std::uint32_t m_head {0U};                     // ring position of the oldest entry
		std::uint32_t m_count {0U};                    // number of entries in m_ring
	};
} // namespace minerva

#endif // MINERVA_UNIQUEENUMQUEUE_h
