// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef TESTS_TESTMESSAGES_h
#define TESTS_TESTMESSAGES_h

#include <array>
#include <cstdint>

#include "config/TypeIds.h"

namespace testmsg {
	struct Msg1 final {
		std::uint8_t value;
	};
	struct Msg4 final {
		std::uint32_t value;
	};
	struct Msg5 final {
		std::array<std::uint8_t, 5U> bytes;
	};
	struct Msg12 final {
		std::uint32_t sequence;
		std::uint32_t a;
		std::uint32_t b;
	};
	struct Msg24 final {
		std::uint32_t sequence;
		std::array<std::uint32_t, 5U> payload;
	};
	struct Msg100 final {
		std::uint32_t sequence;
		std::array<std::uint8_t, 96U> payload;
	};

	static_assert(sizeof(Msg1) == 1U, "unexpected size");
	static_assert(sizeof(Msg4) == 4U, "unexpected size");
	static_assert(sizeof(Msg5) == 5U, "unexpected size");
	static_assert(sizeof(Msg12) == 12U, "unexpected size");
	static_assert(sizeof(Msg24) == 24U, "unexpected size");
	static_assert(sizeof(Msg100) == 100U, "unexpected size");
} // namespace testmsg

#endif // TESTS_TESTMESSAGES_h
