// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "TestRegisters.h"

#include "ral/Bits.h"

#include <catch2/catch_test_macros.hpp>

namespace {

	using test::Mode;
	using test::Set;
	using ModeBits = ral::Bits<Mode>;
	using SetBits = ral::Bits<Set>;

	// The encoding and the decoding of field arrays.
	static_assert(ral::bit_array<3U, 0U>() == 0x30000U);
	static_assert(ral::bits_array<7U, 0U, 2U>() == 0x30100U);
	static_assert(ral::Field<Mode::MODE_0_3>::isArray && !ral::Field<Mode::ENABLE>::isArray);
	static_assert(ral::Field<Mode::MODE_0_3>::count == 4U);
	static_assert(ral::Field<Mode::MODE_0_3>::width == 2U);
	static_assert(ral::Field<Mode::MODE_0_3>::max == 3U);
	static_assert(ral::Field<Set::BR_0_3>::position == 16U);
	static_assert(ral::Field<Set::BR_0_3>::count == 4U);

	// at<T>(index) at compile time
	static_assert(SetBits {}.at<Set::BS_0_3>(2U).set().reg().value == 0x00004U);
	static_assert(SetBits {}.at<Set::BR_0_3>(3U).set().reg().value == 0x80000U);
	static_assert(ModeBits {}.at<Mode::MODE_0_3>(1U).set(2U).reg().value == 0x08U);
	static_assert(ModeBits::create<Mode::ENABLE>().at<Mode::MODE_0_3>(3U).set(3U).reg().value == 0x1C0U);

	TEST_CASE("one field of a field array chosen at run time", "[FieldArray]") {
		std::uint32_t pin = 2U; // not constexpr
		CHECK(SetBits {}.at<Set::BS_0_3>(pin).set().reg().value == 0x00004U);
		CHECK(SetBits {}.at<Set::BR_0_3>(pin).set().reg().value == 0x40000U);
		pin = 3U;
		CHECK(SetBits {}.at<Set::BS_0_3>(pin).set().reg().value == 0x00008U);
	}

	TEST_CASE("set, clear, toggle, get and any of one field", "[FieldArray]") {
		std::uint32_t const pin = 1U;
		std::uint32_t const output = 1U;
		ModeBits const mode = ModeBits {}.at<Mode::MODE_0_3>(0U).set(3U).at<Mode::MODE_0_3>(pin).set(output);
		CHECK(mode.reg().value == 0x07U); // field 1 = 01, field 0 = 11 unchanged
		CHECK(mode.at<Mode::MODE_0_3>(pin).get() == 1U);
		CHECK(mode.at<Mode::MODE_0_3>(0U).get() == 3U);
		CHECK(mode.at<Mode::MODE_0_3>(pin).any());
		CHECK_FALSE(mode.at<Mode::MODE_0_3>(2U).any());
		CHECK(mode.at<Mode::MODE_0_3>(2U).set().reg().value == 0x37U);
		CHECK(mode.at<Mode::MODE_0_3>(0U).clear().reg().value == 0x04U);
		CHECK(mode.at<Mode::MODE_0_3>(pin).toggle().reg().value == 0x0BU);
	}

	TEST_CASE("single fields and a field array in one register", "[FieldArray]") {
		std::uint32_t const pin = 3U;
		ModeBits const mode = ModeBits::create<Mode::ENABLE>().at<Mode::MODE_0_3>(pin).set(2U);
		CHECK(mode.reg().value == 0x180U);
		CHECK(mode.any<Mode::ENABLE>());
	}

} // namespace
