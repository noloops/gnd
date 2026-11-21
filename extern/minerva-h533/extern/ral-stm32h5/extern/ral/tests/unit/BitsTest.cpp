// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "TestRegisters.h"

#include "ral/Bits.h"

#include <catch2/catch_test_macros.hpp>

namespace {

	using test::Ctl;
	using test::Full;
	using CtlBits = ral::Bits<Ctl>;

	// Constant values are computed completely at compile time.
	constexpr CtlBits ac = CtlBits::create<Ctl::A, Ctl::C>();
	static_assert(ac.reg().value == 0x05U);
	static_assert(CtlBits::create<>() == CtlBits {});
	static_assert(ac.set<Ctl::B>().reg().value == 0x07U);
	static_assert(ac.clear<Ctl::A>().reg().value == 0x04U);
	static_assert(ac.toggle<Ctl::A, Ctl::B>().reg().value == 0x06U);
	static_assert(ac.set<Ctl::MODE, 3U>().reg().value == 0x35U);                                 // constant value
	static_assert(ac.set<Ctl::MODE, 3U>().set<Ctl::MODE, 1U>().get<Ctl::MODE>() == 1U);          // replaces the field
	static_assert(ac.set<Ctl::MODE>(3U).reg().value == 0x35U);                                   // run-time form
	static_assert(ac.set<Ctl::B>(true).set<Ctl::A>(false).reg().value == 0x06U);
	static_assert(ac.set<Ctl::WIDE>(std::uint8_t {0xABU}).get<Ctl::WIDE>() == 0xABU);
	static_assert(ral::Bits<Full> {}.set<Full::ALL, 0xFFFFFFFFU>().reg().value == 0xFFFFFFFFU);
	static_assert(ac.any<Ctl::A, Ctl::B>() && !ac.all<Ctl::A, Ctl::B>() && ac.all<Ctl::A, Ctl::C>());
	static_assert((ac | CtlBits::create<Ctl::B>()) == CtlBits::create<Ctl::A, Ctl::B, Ctl::C>());
	static_assert((ac & CtlBits::create<Ctl::C>()) == CtlBits::create<Ctl::C>());
	static_assert((ac ^ CtlBits::create<Ctl::A, Ctl::B>()) == CtlBits::create<Ctl::B, Ctl::C>());
	static_assert((ac & ~CtlBits::create<Ctl::A>()) == CtlBits::create<Ctl::C>());
	static_assert(ac != CtlBits {});

	constexpr CtlBits compound() noexcept {
		CtlBits b {};
		b |= CtlBits::create<Ctl::A, Ctl::B>();
		b &= CtlBits::create<Ctl::B, Ctl::C>();
		b ^= CtlBits::create<Ctl::C>();
		return b;
	}
	static_assert(compound() == CtlBits::create<Ctl::B, Ctl::C>());

	// The same at run time.

	TEST_CASE("create, set, clear and toggle", "[Bits]") {
		CtlBits const b = CtlBits::create<Ctl::A, Ctl::C>();
		CHECK(b.reg().value == 0x05U);
		CHECK(b.set<Ctl::B>().reg().value == 0x07U);
		CHECK(b.clear<Ctl::A>().reg().value == 0x04U);
		CHECK(b.toggle<Ctl::A, Ctl::B>().reg().value == 0x06U);
	}

	TEST_CASE("set a field to a constant value", "[Bits]") {
		CtlBits const b = CtlBits {}.set<Ctl::MODE, 2U>().set<Ctl::WIDE, 0x5AU>();
		CHECK(b.reg().value == 0x5A20U);
	}

	TEST_CASE("set a field to a run-time value", "[Bits]") {
		std::uint32_t mode = 2U; // not constexpr
		std::uint8_t wide = 0x5AU;
		CtlBits const b = CtlBits {}.set<Ctl::MODE>(mode).set<Ctl::WIDE>(wide);
		CHECK(b.reg().value == 0x5A20U);
		mode = 3U;
		CHECK(b.set<Ctl::MODE>(mode).get<Ctl::MODE>() == 3U);
		CHECK(b.get<Ctl::WIDE>() == 0x5AU);
	}

	TEST_CASE("set a single bit from a bool", "[Bits]") {
		bool on = true;
		CHECK(CtlBits {}.set<Ctl::B>(on).reg().value == 0x02U);
		on = false;
		CHECK(CtlBits::create<Ctl::B>().set<Ctl::B>(on).reg().value == 0x00U);
	}

	TEST_CASE("any and all", "[Bits]") {
		CtlBits const b = CtlBits::create<Ctl::A, Ctl::C>();
		CHECK(b.any<Ctl::A, Ctl::B>());
		CHECK_FALSE(b.any<Ctl::B>());
		CHECK(b.all<Ctl::A, Ctl::C>());
		CHECK_FALSE(b.all<Ctl::A, Ctl::B>());
	}

	TEST_CASE("operators", "[Bits]") {
		CtlBits const a = CtlBits::create<Ctl::A, Ctl::C>();
		CtlBits const b = CtlBits::create<Ctl::A, Ctl::B>();
		CHECK((a | b) == CtlBits::create<Ctl::A, Ctl::B, Ctl::C>());
		CHECK((a & b) == CtlBits::create<Ctl::A>());
		CHECK((a ^ b) == CtlBits::create<Ctl::B, Ctl::C>());
		CHECK((a & ~b) == CtlBits::create<Ctl::C>());
		CHECK(a != b);
		CHECK(compound() == CtlBits::create<Ctl::B, Ctl::C>());
	}

} // namespace
