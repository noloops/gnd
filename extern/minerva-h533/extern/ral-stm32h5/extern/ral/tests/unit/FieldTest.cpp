// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "TestRegisters.h"

#include "ral/Field.h"

namespace {

	using ral::Field;
	using test::Ctl;
	using test::Full;

	// bit<>() and bits<>() exist only at compile time: the encoding is checked here ...
	static_assert(ral::bit<0U>() == 0x000U);
	static_assert(ral::bit<13U>() == 0x00DU);
	static_assert(ral::bit<31U>() == 0x01FU);
	static_assert(ral::bits<13U, 12U>() == 0x10CU);
	static_assert(ral::bits<15U, 4U>() == 0xB04U);
	static_assert(ral::bits<31U, 0U>() == 0x1F00U);

	// ... and the decoding. A wrong position is a compile error (tests/compile_fail).
	static_assert(Field<Ctl::A>::position == 0U);
	static_assert(Field<Ctl::A>::width == 1U);
	static_assert(Field<Ctl::A>::max == 1U);
	static_assert(Field<Ctl::A>::mask == 0x0001U);
	static_assert(Field<Ctl::C>::mask == 0x0004U);
	static_assert(Field<Ctl::MODE>::position == 4U);
	static_assert(Field<Ctl::MODE>::width == 2U);
	static_assert(Field<Ctl::MODE>::max == 3U);
	static_assert(Field<Ctl::MODE>::mask == 0x0030U);
	static_assert(Field<Ctl::WIDE>::mask == 0xFF00U);
	static_assert(Field<Full::ALL>::width == 32U);
	static_assert(Field<Full::ALL>::max == 0xFFFFFFFFU);
	static_assert(Field<Full::ALL>::mask == 0xFFFFFFFFU);

} // namespace
