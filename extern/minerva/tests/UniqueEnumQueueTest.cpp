// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>

#include <gtest/gtest.h>

#include "minerva/UniqueEnumQueue.h"

namespace {
	enum class Color : std::uint8_t {
		Red,
		Green,
		Blue,
		Black
	};

	using ColorQueue = minerva::UniqueEnumQueue<Color, Color::Red, Color::Green, Color::Blue>;

	TEST(UniqueEnumQueueTest, PopsInOrderOfFirstPush) {
		ColorQueue queue {};
		EXPECT_TRUE(queue.isEmpty());
		EXPECT_TRUE(queue.push(Color::Blue));
		EXPECT_TRUE(queue.push(Color::Red));
		EXPECT_TRUE(queue.push(Color::Blue)); // already queued: unchanged
		EXPECT_TRUE(queue.push(Color::Green));

		Color color {Color::Black};
		ASSERT_TRUE(queue.pop(color));
		EXPECT_EQ(color, Color::Blue);
		ASSERT_TRUE(queue.pop(color));
		EXPECT_EQ(color, Color::Red);
		ASSERT_TRUE(queue.pop(color));
		EXPECT_EQ(color, Color::Green);
		EXPECT_FALSE(queue.pop(color));
		EXPECT_EQ(color, Color::Green); // unchanged
		EXPECT_TRUE(queue.isEmpty());
	}

	TEST(UniqueEnumQueueTest, RejectsValuesNotAllowed) {
		ColorQueue queue {};
		EXPECT_FALSE(queue.push(Color::Black));
		EXPECT_TRUE(queue.isEmpty());
	}

	TEST(UniqueEnumQueueTest, ValueCanBeQueuedAgainAfterPopAndWrapsAround) {
		ColorQueue queue {};
		Color color {Color::Black};
		for (std::uint32_t round {0U}; round < 5U; ++round) {
			EXPECT_TRUE(queue.push(Color::Red));
			EXPECT_TRUE(queue.push(Color::Green));
			ASSERT_TRUE(queue.pop(color));
			EXPECT_EQ(color, Color::Red);
			ASSERT_TRUE(queue.pop(color));
			EXPECT_EQ(color, Color::Green);
		}
		EXPECT_TRUE(queue.isEmpty());
	}

	TEST(UniqueEnumQueueTest, ClearDiscardsAll) {
		ColorQueue queue {};
		EXPECT_TRUE(queue.push(Color::Red));
		EXPECT_TRUE(queue.push(Color::Green));
		queue.clear();
		EXPECT_TRUE(queue.isEmpty());
		EXPECT_TRUE(queue.push(Color::Red)); // bit mask was cleared as well
		Color color {Color::Black};
		ASSERT_TRUE(queue.pop(color));
		EXPECT_EQ(color, Color::Red);
	}
} // namespace
