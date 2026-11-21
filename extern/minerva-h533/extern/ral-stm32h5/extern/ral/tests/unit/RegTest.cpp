// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "TestRegisters.h"

#include "ral/Bits.h"
#include "ral/Reg.h"

#include <catch2/catch_test_macros.hpp>

namespace {

	using ral::Reg;
	using test::Ctl;
	using CtlBits = ral::Bits<Ctl>;

	// Which types are accepted as register enums
	enum class Int : int { X };
	enum Plain { Y };
	enum PlainFixed : std::uint32_t { Z };
	static_assert(ral::detail::isRegisterEnum<Ctl>);
	static_assert(!ral::detail::isRegisterEnum<Int>);
	static_assert(!ral::detail::isRegisterEnum<Plain>);
	static_assert(!ral::detail::isRegisterEnum<PlainFixed>);
	static_assert(!ral::detail::isRegisterEnum<std::uint32_t>);

	// One register is one 32-bit word, so a struct of Reg matches the register map.
	static_assert(sizeof(Reg<Ctl>) == 4U);

	// A dummy register in RAM, accessed like a hardware register through a pointer to volatile.
	struct Block final {
		Reg<Ctl> CTL;
	};

	TEST_CASE("Writing through a pointer to volatile", "[Reg]") {
		Block block {};
		volatile Block* const p = &block;

		p->CTL = CtlBits::create<Ctl::A, Ctl::C>().reg();

		CHECK(block.CTL.value == 0x05U);
	}

	TEST_CASE("Reading through a pointer to volatile", "[Reg]") {
		Block block {};
		block.CTL.value = 0x0235U;
		volatile Block* const p = &block;

		CtlBits const ctl {p->CTL};

		CHECK(ctl.get<Ctl::WIDE>() == 0x02U);
		CHECK(ctl.get<Ctl::MODE>() == 3U);
		CHECK(ctl.all<Ctl::A, Ctl::C>());
		CHECK_FALSE(ctl.any<Ctl::B>());
	}

	TEST_CASE("Read-modify-write through a pointer to volatile", "[Reg]") {
		Block block {};
		block.CTL.value = 0x0031U;
		volatile Block* const p = &block;

		p->CTL = CtlBits {p->CTL}.clear<Ctl::A>().set<Ctl::MODE>(1U).set<Ctl::B>(true).reg();

		CHECK(block.CTL.value == 0x0012U);
	}

	TEST_CASE("Address of a register in its block", "[Reg]") {
		struct Two final {
			Reg<Ctl> FIRST;
			Reg<Ctl> SECOND;
		};
		Two two {};
		volatile Two const& r = two;

		CHECK(ral::addressOf(r.SECOND) - ral::addressOf(r.FIRST) == 4U);
		CHECK(ral::addressOf(r.FIRST) == reinterpret_cast<std::uintptr_t>(&two));
	}

	TEST_CASE("Assigning a non-volatile Reg", "[Reg]") {
		Reg<Ctl> r {};
		r = CtlBits::create<Ctl::B>().reg();
		CHECK(r.value == 0x02U);
	}

} // namespace
