// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef RAL_BITS_H
#define RAL_BITS_H

#include "ral/Errors.h"
#include "ral/Field.h"
#include "ral/Reg.h"

#include <cstdint>
#include <type_traits>

namespace ral {

	template <typename E, E T>
	class BitsAt;

	/// Builds and evaluates a value of the register type E. Immutable: every operation returns a new Bits.
	/// Knows nothing about addresses. Use with a local alias, e.g. using Cr1Bits = ral::Bits<Cr1>;
	///
	///   usart->CR1 = Cr1Bits::create<Cr1::UE, Cr1::TE>().reg();          write
	///   Cr1Bits const cr1 {usart->CR1};                                   read
	///   usart->CR1 = Cr1Bits {usart->CR1}.set<Cr1::RXNEIE>().reg();       read-modify-write
	///
	/// A field of a field array (e.g. MODE_0_15, index = pin) is chosen with at<T>(index):
	///   port.MODER = ModerBits {port.MODER}.at<Moder::MODE_0_15>(pin).set(1U).reg();
	template <typename E>
	class Bits final {
	public:
		static_assert(sizeof(Reg<E>) == sizeof(std::uint32_t), "Reg<E> must be one 32-bit register");

		/// Bits with the fields T set; create<>() is empty.
		template <E... T>
		[[nodiscard]] static constexpr Bits create() noexcept {
			return Bits {maskOf<T...>()};
		}

		constexpr Bits() noexcept = default;

		constexpr explicit Bits(Reg<E> const& reg) noexcept : m_value {reg.value} {}

		/// Through a pointer to volatile: Cr1Bits b {usart->CR1}; is one read access. Not constexpr, as it reads
		/// volatile.
		explicit Bits(Reg<E> const volatile& reg) noexcept : m_value {reg.value} {}

		// assignment operator, copy and move ctors are defaulted

		[[nodiscard]] constexpr Reg<E> reg() const noexcept { return Reg<E> {m_value}; }

		// --- modify ---

		template <E... T>
		[[nodiscard]] constexpr Bits set() const noexcept {
			return Bits {m_value | maskOf<T...>()};
		}

		template <E... T>
		[[nodiscard]] constexpr Bits clear() const noexcept {
			return Bits {m_value & ~maskOf<T...>()};
		}

		template <E... T>
		[[nodiscard]] constexpr Bits toggle() const noexcept {
			return Bits {m_value ^ maskOf<T...>()};
		}

		/// set<T, value>() for a constant value of a field: a value too large is a compile error (static_assert).
		/// Use it for every constant; set<T>(value) is for values known only at run time.
		template <E T, std::uint32_t V>
		[[nodiscard]] constexpr Bits set() const noexcept {
			static_assert(!Field<T>::isArray, "a field array needs at<T>(index)");
			static_assert(V <= Field<T>::max, "the value does not fit into the field");
			return Bits {(m_value & ~Field<T>::mask) | (V << Field<T>::position)};
		}

		/// set<T>(bool) for a single bit, set<T>(unsigned) for a value of a field known only at run time.
		/// One template instead of two overloads: no ambiguity for 3, uint8_t or similar. Signed values and
		/// types wider than 32 bits are rejected. A value too large for the field is an assert at run time
		/// (ral_assert_failed(RalAssertId::ValueOutOfRange)) and a compile error in a constant expression.
		template <E T, typename V>
		[[nodiscard]] constexpr Bits set(V const v) const noexcept {
			static_assert(!Field<T>::isArray, "a field array needs at<T>(index)");
			if constexpr (std::is_same_v<V, bool>) {
				static_assert(Field<T>::width == 1U, "set<T>(bool) is for single bits");
				return v ? set<T>() : clear<T>();
			} else {
				return Bits {insert(m_value, Field<T>::position, Field<T>::max, v)};
			}
		}

		/// One field of the field array T, chosen by index at run time, e.g. at<Moder::MODE_0_15>(pin). An index
		/// too large is an assert at run time (ral_assert_failed(RalAssertId::IndexOutOfRange)) and a compile error
		/// in a constant expression.
		template <E T>
		[[nodiscard]] constexpr BitsAt<E, T> at(std::uint32_t const index) const noexcept {
			static_assert(Field<T>::isArray, "not a field array: at<T>(index) is for literals made by bit_array() "
			                                 "or bits_array()");
			if (index >= Field<T>::count) {
				ral_assert_failed(RalAssertId::IndexOutOfRange);
			}
			return BitsAt<E, T> {m_value, Field<T>::position + (index * Field<T>::width)};
		}

		// --- read ---

		/// Value of the field T, shifted down to bit 0.
		template <E T>
		[[nodiscard]] constexpr std::uint32_t get() const noexcept {
			static_assert(!Field<T>::isArray, "a field array needs at<T>(index)");
			return (m_value & Field<T>::mask) >> Field<T>::position;
		}

		/// True if any bit of the fields T is set.
		template <E... T>
		[[nodiscard]] constexpr bool any() const noexcept {
			return (m_value & maskOf<T...>()) != 0U;
		}

		/// True if all bits of the fields T are set.
		template <E... T>
		[[nodiscard]] constexpr bool all() const noexcept {
			return (m_value & maskOf<T...>()) == maskOf<T...>();
		}

		// --- operators (hidden friends: only for Bits<E>, never between different registers) ---

		[[nodiscard]] friend constexpr Bits operator~(Bits const a) noexcept { return Bits {~a.m_value}; }
		[[nodiscard]] friend constexpr Bits operator|(Bits const a, Bits const b) noexcept { return Bits {a.m_value | b.m_value}; }
		[[nodiscard]] friend constexpr Bits operator&(Bits const a, Bits const b) noexcept { return Bits {a.m_value & b.m_value}; }
		[[nodiscard]] friend constexpr Bits operator^(Bits const a, Bits const b) noexcept { return Bits {a.m_value ^ b.m_value}; }
		[[nodiscard]] friend constexpr bool operator==(Bits const a, Bits const b) noexcept { return a.m_value == b.m_value; }
		[[nodiscard]] friend constexpr bool operator!=(Bits const a, Bits const b) noexcept { return a.m_value != b.m_value; }

		constexpr Bits& operator|=(Bits const b) noexcept { m_value |= b.m_value; return *this; }
		constexpr Bits& operator&=(Bits const b) noexcept { m_value &= b.m_value; return *this; }
		constexpr Bits& operator^=(Bits const b) noexcept { m_value ^= b.m_value; return *this; }

	private:
		template <typename R, R T>
		friend class BitsAt;

		constexpr explicit Bits(std::uint32_t const v) noexcept : m_value {v} {}

		template <E T>
		static constexpr std::uint32_t maskOfOne() noexcept {
			static_assert(!Field<T>::isArray, "a field array needs at<T>(index)");
			return Field<T>::mask;
		}

		template <E... T>
		static constexpr std::uint32_t maskOf() noexcept {
			return (maskOfOne<T>() | ... | 0U);
		}

		/// value with the field at position (largest value max) replaced by v; v too large: assert.
		template <typename V>
		static constexpr std::uint32_t insert(std::uint32_t const value, std::uint32_t const position,
		                                      std::uint32_t const max, V const v) noexcept {
			static_assert(std::is_unsigned_v<V> && !std::is_same_v<V, bool> && (sizeof(V) <= sizeof(std::uint32_t)),
			              "the value of a field is unsigned and at most 32 bits");
			std::uint32_t const fieldValue = v;
			if (fieldValue > max) {
				ral_assert_failed(RalAssertId::ValueOutOfRange);
			}
			return (value & ~(max << position)) | (fieldValue << position);
		}

		std::uint32_t m_value {0U};
	};

	/// One field of the field array T in a value of the register type E, made by Bits<E>::at<T>(index). Width and
	/// largest value come from Field<T>; only the position depends on the index. The operations have no template
	/// argument and give a Bits<E> again. Only as a temporary:
	///   ModerBits {port.MODER}.at<Moder::MODE_0_15>(pin).set(1U)        field to a value
	///   BsrrBits {}.at<Bsrr::BS_0_15>(pin).set()                        all bits of the field
	///   IdrBits {port.IDR}.at<Idr::ID_0_15>(pin).any()                  read
	template <typename E, E T>
	class BitsAt final {
	public:
		[[nodiscard]] constexpr Bits<E> set() const noexcept { return Bits<E> {m_value | mask()}; }
		[[nodiscard]] constexpr Bits<E> clear() const noexcept { return Bits<E> {m_value & ~mask()}; }
		[[nodiscard]] constexpr Bits<E> toggle() const noexcept { return Bits<E> {m_value ^ mask()}; }

		/// The field to the value v (unsigned, at most 32 bits); a value too large is an assert at run time
		/// (ral_assert_failed(RalAssertId::ValueOutOfRange)). For single bits use set() or clear().
		template <typename V>
		[[nodiscard]] constexpr Bits<E> set(V const v) const noexcept {
			static_assert(!std::is_same_v<V, bool>, "for single bits use set() or clear()");
			return Bits<E> {Bits<E>::insert(m_value, m_position, Field<T>::max, v)};
		}

		/// Value of the field, shifted down to bit 0.
		[[nodiscard]] constexpr std::uint32_t get() const noexcept { return (m_value & mask()) >> m_position; }

		/// True if any bit of the field is set.
		[[nodiscard]] constexpr bool any() const noexcept { return (m_value & mask()) != 0U; }

	private:
		friend class Bits<E>;

		constexpr BitsAt(std::uint32_t const value, std::uint32_t const position) noexcept
		    : m_value {value}, m_position {position} {}

		[[nodiscard]] constexpr std::uint32_t mask() const noexcept { return Field<T>::max << m_position; }

		std::uint32_t m_value;
		std::uint32_t m_position; // of the field chosen by the index
	};

} // namespace ral

#endif // RAL_BITS_H
