// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include "app/modules/TextBuffer.h"

namespace {
	using app::TextBuffer;

	TEST(TextBufferTest, AppendsTextAndDecimals) {
		TextBuffer buffer {};
		static_cast<void>(buffer.append("a=").appendDecimal(0U).append(", b=").appendDecimal(4294967295U));
		EXPECT_STREQ(buffer.text(), "a=0, b=4294967295");
	}

	TEST(TextBufferTest, TruncatesAtCapacity) {
		TextBuffer buffer {};
		for (std::uint32_t i {0U}; i < 100U; ++i) {
			static_cast<void>(buffer.append('x'));
		}
		EXPECT_EQ(buffer.length(), TextBuffer::kCapacity - 1U);
		EXPECT_EQ(std::string(buffer.text()), std::string(TextBuffer::kCapacity - 1U, 'x'));
	}
} // namespace
