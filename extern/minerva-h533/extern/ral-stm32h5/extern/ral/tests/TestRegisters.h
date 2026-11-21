// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef RAL_TESTS_TESTREGISTERS_H
#define RAL_TESTS_TESTREGISTERS_H

#include "ral/Field.h"

#include <cstdint>

/// Made-up registers for the tests of the infrastructure.
namespace test {

	enum class Ctl : std::uint32_t {
		// Bits 31:16 Reserved
		WIDE = ral::bits<15U, 8U>(),
		// Bits 7:6 Reserved
		MODE = ral::bits<5U, 4U>(),
		// Bit 3 Reserved
		C = ral::bit<2U>(),
		B = ral::bit<1U>(),
		A = ral::bit<0U>(),
	};

	enum class Full : std::uint32_t {
		ALL = ral::bits<31U, 0U>(),
	};

	enum class Other : std::uint32_t {
		X = ral::bit<0U>(),
	};

	/// As GPIO: field arrays (one field per pin), as the generator writes them.
	enum class Mode : std::uint32_t {
		// Bits 31:9 Reserved
		ENABLE = ral::bit<8U>(),
		MODE_0_3 = ral::bits_array<7U, 0U, 2U>(), // 4 fields of 2 bits
	};

	enum class Set : std::uint32_t {
		// Bits 31:20 Reserved
		BR_0_3 = ral::bit_array<19U, 16U>(), // 4 fields of 1 bit
		// Bits 15:4 Reserved
		BS_0_3 = ral::bit_array<3U, 0U>(),
	};

} // namespace test

#endif // RAL_TESTS_TESTREGISTERS_H
