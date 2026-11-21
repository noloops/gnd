// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef RAL_FIELD_H
#define RAL_FIELD_H

#include <cstdint>
#include <type_traits>

/// Infrastructure for the register enums: encoding of a field in an enum literal and its decoding.
///   bits 4:0    position of the lowest bit (0..31)
///   bits 12:8   width - 1 (of one field of an array), so a single bit is encoded by its position alone
///   bits 20:16  number of fields - 1: 0 for a field, 1 to 31 for a field array
///
/// A field array is fields of the same width without gaps, chosen by an index at run time: e.g. MODE_0_15, the
/// fields of the pins 0 to 15 of a GPIO port (index = pin). Bits<E>::at<T>(index) gives one of its fields.
///
/// bit<>(), bits<>(), bit_array<>() and bits_array<>() take the positions as template arguments: they exist only at
/// compile time, a wrong position is a static_assert, and there is nothing to check at run time.
namespace ral {

	/// Single bit, as in the reference manual ("Bit 13"): ral::bit<13U>().
	template <std::uint32_t Position>
	constexpr std::uint32_t bit() noexcept {
		static_assert(Position <= 31U, "bit position above 31");
		return Position;
	}

	/// Field of two or more bits, as in the reference manual ("Bits 13:12"): ral::bits<13U, 12U>(). For a single
	/// bit use bit().
	template <std::uint32_t Hi, std::uint32_t Lo>
	constexpr std::uint32_t bits() noexcept {
		static_assert(Hi <= 31U, "bit position above 31");
		static_assert(Hi > Lo, "hi must be above lo; for a single bit use bit()");
		return Lo | ((Hi - Lo) << 8U);
	}

	/// Field array of single bits in the bits Hi:Lo, one bit per field: ral::bit_array<15U, 0U>() is 16 fields,
	/// field 0 at bit 0.
	template <std::uint32_t Hi, std::uint32_t Lo>
	constexpr std::uint32_t bit_array() noexcept {
		static_assert(Hi <= 31U, "bit position above 31");
		static_assert(Hi > Lo, "hi must be above lo; a field array has at least two fields");
		return Lo | ((Hi - Lo) << 16U);
	}

	/// Field array of fields of Width bits in the bits Hi:Lo: ral::bits_array<31U, 0U, 2U>() is 16 fields of 2 bits,
	/// field 0 at bits 1:0. For fields of one bit use bit_array().
	template <std::uint32_t Hi, std::uint32_t Lo, std::uint32_t Width>
	constexpr std::uint32_t bits_array() noexcept {
		static_assert(Hi <= 31U, "bit position above 31");
		static_assert(Hi > Lo, "hi must be above lo");
		static_assert(Width >= 2U, "for fields of one bit use bit_array()");
		static_assert(((Hi - Lo + 1U) % Width) == 0U, "the width does not divide the bits hi:lo");
		static_assert(((Hi - Lo + 1U) / Width) >= 2U, "a field array has at least two fields");
		return Lo | ((Width - 1U) << 8U) | ((((Hi - Lo + 1U) / Width) - 1U) << 16U);
	}

	/// Position, width, number, largest value and mask of the field F (an enum literal), all known at compile time.
	/// For a field array: position and width of field 0, count the number of fields, max of one field.
	template <auto F>
	struct Field final {
		static_assert(std::is_enum_v<decltype(F)>, "a field is an enum literal");

		static constexpr std::uint32_t raw = static_cast<std::uint32_t>(F);
		static_assert((raw & ~0x1F1F1FU) == 0U,
		              "invalid encoding: define the literal with ral::bit(), bits(), bit_array() or bits_array()");

		static constexpr std::uint32_t position = raw & 0x1FU;
		static constexpr std::uint32_t width = ((raw >> 8U) & 0x1FU) + 1U;
		static constexpr std::uint32_t count = ((raw >> 16U) & 0x1FU) + 1U;
		static constexpr bool isArray = count > 1U;
		static_assert((position + (width * count)) <= 32U, "field exceeds bit 31");

		static constexpr std::uint32_t max = (width >= 32U) ? 0xFFFFFFFFU : ((1U << width) - 1U);
		static constexpr std::uint32_t mask = max << position; // of a field; of field 0 of an array
	};

} // namespace ral

#endif // RAL_FIELD_H
