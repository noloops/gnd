// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// The asserts of ral at run time call the hook with their RalAssertId. The hook must not return, so this is a
// program of its own, called once per case: CTest passes if it prints the line of the hook.
//   ral_assert_test value   Bits<E>::set<T>(value) with a value too large    -> ral_assert_failed(1)
//   ral_assert_test index   FieldArray with an index too large               -> ral_assert_failed(2)

#include "TestRegisters.h"
#include "ral/Bits.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

void ral::ral_assert_failed(ral::RalAssertId const assertId) noexcept {
	std::printf("ral_assert_failed(%u)\n", static_cast<unsigned>(assertId));
	std::exit(0);
}

int main(int const argc, char** const argv) {
	// A value known only at run time: argc is 2.
	std::uint32_t const two = static_cast<std::uint32_t>(argc);
	if ((argc == 2) && (std::strcmp(argv[1], "value") == 0)) {
		// 2 + 2 = 4 does not fit into the 2-bit field MODE
		ral::Bits<test::Ctl> const b = ral::Bits<test::Ctl> {}.set<test::Ctl::MODE>(two + 2U);
		std::printf("not reached: 0x%08X\n", static_cast<unsigned>(b.reg().value));
	} else if ((argc == 2) && (std::strcmp(argv[1], "index") == 0)) {
		// 2 + 2 = 4: the array has the fields 0 to 3
		ral::Bits<test::Set> const b = ral::Bits<test::Set> {}.at<test::Set::BS_0_3>(two + 2U).set();
		std::printf("not reached: 0x%08X\n", static_cast<unsigned>(b.reg().value));
	} else {
		std::printf("usage: ral_assert_test value|index\n");
	}
	return 1;
}
