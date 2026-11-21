// The hook of ral for the unit tests: no test may reach it.

#include "ral/Errors.h"

#include <cstdio>
#include <cstdlib>

void ral::ral_assert_failed(ral::RalAssertId const assertId) noexcept {
	std::fprintf(stderr, "unexpected ral_assert_failed(%u)\n", static_cast<unsigned>(assertId));
	std::abort();
}
