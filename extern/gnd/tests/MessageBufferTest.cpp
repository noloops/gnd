// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <deque>
#include <type_traits>

#include <gtest/gtest.h>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"

#include "TestMessages.h"
#include "support/AssertPattern.h"
#include "support/CriticalSectionMock.h"
#include "support/PushMsg.h"

namespace {
	using gnd::buffer::IdleManager;
	using gnd::RawMsg;
	using gnd::buffer::MessageBuffer;
	using testsupport::assertPattern;
	using testsupport::pushMsg;

	static_assert(!std::is_copy_constructible_v<MessageBuffer>, "MessageBuffer must not be copyable");
	static_assert(!std::is_copy_assignable_v<MessageBuffer>, "MessageBuffer must not be copyable");
	static_assert(!std::is_move_constructible_v<MessageBuffer>, "MessageBuffer must not be movable");
	static_assert(!std::is_move_assignable_v<MessageBuffer>, "MessageBuffer must not be movable");

	// Record sizes: internal header 6 bytes (3 x uint16), payload padded to alignof(Header) = 2.
	// Test RecordSizes verifies these assumptions so a layout change is noticed immediately.
	constexpr std::size_t kRecordSizeMsg1 {8U};
	constexpr std::size_t kRecordSizeMsg4 {10U};
	constexpr std::size_t kRecordSizeMsg5 {12U};
	constexpr std::size_t kRecordSizeMsg12 {18U};
	constexpr std::size_t kRecordSizeMsg24 {30U};

	template <typename T>
	T read(RawMsg const& element) {
		T msg {};
		std::memcpy(&msg, element.pData, sizeof(T));
		return msg;
	}

	std::uint32_t popMsg4(MessageBuffer& buffer) {
		RawMsg element {};
		EXPECT_TRUE(buffer.peek(element));
		EXPECT_EQ(element.typeId, gnd::TypeIdOf<testmsg::Msg4>::kValue);
		std::uint32_t const value {read<testmsg::Msg4>(element).value};
		buffer.release();
		return value;
	}

	class BipMsgBufferTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testsupport::resetCriticalSectionStats();
		}
	};

	TEST_F(BipMsgBufferTest, NewBufferIsEmpty) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		RawMsg element {};
		EXPECT_FALSE(buffer.peek(element));
		EXPECT_EQ(buffer.used(), 0U);
		EXPECT_EQ(buffer.capacity(), 64U);
	}

	TEST_F(BipMsgBufferTest, RecordSizes) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		RawMsg element {};

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg1 {1U}));
		EXPECT_EQ(buffer.used(), kRecordSizeMsg1);
		ASSERT_TRUE(buffer.peek(element));
		buffer.release();

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_EQ(buffer.used(), kRecordSizeMsg4);
		ASSERT_TRUE(buffer.peek(element));
		buffer.release();

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg12 {1U, 2U, 3U}));
		EXPECT_EQ(buffer.used(), kRecordSizeMsg12);
		ASSERT_TRUE(buffer.peek(element));
		buffer.release();

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg24 {1U, {}}));
		EXPECT_EQ(buffer.used(), kRecordSizeMsg24);
		ASSERT_TRUE(buffer.peek(element));
		buffer.release();
	}

	TEST_F(BipMsgBufferTest, PushPeekReleaseRoundTrip) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		testmsg::Msg12 const sent {42U, 0xDEADBEEFU, 7U};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleB>(buffer, sent));

		RawMsg element {};
		ASSERT_TRUE(buffer.peek(element));
		EXPECT_EQ(element.receiver, config::ModuleId::ModuleB);
		EXPECT_EQ(element.typeId, gnd::TypeIdOf<testmsg::Msg12>::kValue);
		EXPECT_EQ(element.size, sizeof(testmsg::Msg12));
		testmsg::Msg12 const received {read<testmsg::Msg12>(element)};
		EXPECT_EQ(received.sequence, 42U);
		EXPECT_EQ(received.a, 0xDEADBEEFU);
		EXPECT_EQ(received.b, 7U);

		buffer.release();
		EXPECT_FALSE(buffer.peek(element));
		EXPECT_EQ(buffer.used(), 0U);
	}

	TEST_F(BipMsgBufferTest, PayloadIsPaddedToRecordAlignment) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		testmsg::Msg5 const sent {{1U, 2U, 3U, 4U, 5U}};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, sent));
		EXPECT_EQ(buffer.used(), kRecordSizeMsg5);

		RawMsg element {};
		ASSERT_TRUE(buffer.peek(element));
		EXPECT_EQ(element.size, 5U);
		EXPECT_EQ(read<testmsg::Msg5>(element).bytes, sent.bytes);
		buffer.release();
	}

	TEST_F(BipMsgBufferTest, FifoOrder) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U}));
		EXPECT_EQ(popMsg4(buffer), 1U);
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {3U}));
		EXPECT_EQ(popMsg4(buffer), 2U);
		EXPECT_EQ(popMsg4(buffer), 3U);
	}

	TEST_F(BipMsgBufferTest, TakePeakReturnsHighestFillLevel) {
		std::array<std::uint8_t, 60U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U})); // 10
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U})); // 20
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {3U})); // 30
		static_cast<void>(popMsg4(buffer));
		static_cast<void>(popMsg4(buffer));
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {4U})); // 20
		EXPECT_EQ(buffer.takePeak(), 3U * kRecordSizeMsg4); // the highest level, not the current one
	}

	TEST_F(BipMsgBufferTest, TakePeakOfEmptyBufferIsZero) {
		std::array<std::uint8_t, 60U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_EQ(buffer.takePeak(), 0U);
	}

	TEST_F(BipMsgBufferTest, TakePeakEqualsCapacityWhenExactlyFull) {
		std::array<std::uint8_t, 20U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U}));
		EXPECT_EQ(buffer.takePeak(), buffer.capacity());
	}

	TEST_F(BipMsgBufferTest, OverflowSetsPeakAboveCapacity) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		for (std::uint32_t i {1U}; i <= 6U; ++i) {
			EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {i})); // 60
		}
		EXPECT_FALSE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {7U})); // 4 bytes free
		static_cast<void>(popMsg4(buffer));
		EXPECT_EQ(buffer.takePeak(), buffer.capacity() + 1U); // stays visible until taken
	}

	TEST_F(BipMsgBufferTest, TakePeakRestartsFromCurrentFillLevel) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U}));
		static_cast<void>(popMsg4(buffer));
		EXPECT_EQ(buffer.takePeak(), 2U * kRecordSizeMsg4);
		EXPECT_EQ(buffer.takePeak(), kRecordSizeMsg4); // not 0: one message is still in the buffer
	}

	TEST_F(BipMsgBufferTest, FullRejectsAndKeepsContent) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		for (std::uint32_t i {1U}; i <= 6U; ++i) {
			EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {i}));
		}
		EXPECT_EQ(buffer.used(), 60U);
		EXPECT_FALSE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {7U})); // only 4 bytes free
		EXPECT_EQ(buffer.used(), 60U);
		for (std::uint32_t i {1U}; i <= 6U; ++i) {
			EXPECT_EQ(popMsg4(buffer), i);
		}
		RawMsg element {};
		EXPECT_FALSE(buffer.peek(element));
	}

	TEST_F(BipMsgBufferTest, ExactFit) {
		std::array<std::uint8_t, 40U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		for (std::uint32_t i {1U}; i <= 4U; ++i) {
			EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {i}));
		}
		EXPECT_EQ(buffer.used(), 40U);
		EXPECT_FALSE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg1 {9U}));
	}

	TEST_F(BipMsgBufferTest, WrapsIntoRegionB) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		for (std::uint32_t i {1U}; i <= 6U; ++i) {
			EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {i})); // A: [0, 60)
		}
		EXPECT_EQ(popMsg4(buffer), 1U);
		EXPECT_EQ(popMsg4(buffer), 2U); // A: [20, 60)

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {7U})); // B: [0, 10)
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {8U})); // B: [0, 20)
		EXPECT_FALSE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {9U})); // B runs into A
		EXPECT_EQ(buffer.used(), 60U);

		for (std::uint32_t i {3U}; i <= 8U; ++i) {
			EXPECT_EQ(popMsg4(buffer), i);
		}
		RawMsg element {};
		EXPECT_FALSE(buffer.peek(element));
		EXPECT_EQ(buffer.used(), 0U);
	}

	TEST_F(BipMsgBufferTest, FragmentationCanReturnFull) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		for (std::uint32_t i {1U}; i <= 5U; ++i) {
			EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {i})); // A: [0, 50)
		}
		EXPECT_EQ(popMsg4(buffer), 1U);
		EXPECT_EQ(popMsg4(buffer), 2U); // A: [20, 50) -> 34 bytes free, but at most 20 contiguous

		testmsg::Msg24 const large {99U, {}}; // Record 30 Bytes
		EXPECT_FALSE(pushMsg<config::ModuleId::ModuleA>(buffer, large));
		EXPECT_EQ(popMsg4(buffer), 3U);
		EXPECT_EQ(popMsg4(buffer), 4U);
		EXPECT_EQ(popMsg4(buffer), 5U);
	}

	TEST_F(BipMsgBufferTest, DrainedBufferStartsAgainAtBeginning) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		for (std::uint32_t round {0U}; round < 3U; ++round) {
			for (std::uint32_t i {1U}; i <= 6U; ++i) {
				EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {i}));
			}
			for (std::uint32_t i {1U}; i <= 6U; ++i) {
				EXPECT_EQ(popMsg4(buffer), i);
			}
		}
	}

	TEST_F(BipMsgBufferTest, PeekTwiceReturnsSameElement) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U}));
		RawMsg first {};
		RawMsg second {};
		ASSERT_TRUE(buffer.peek(first));
		ASSERT_TRUE(buffer.peek(second));
		EXPECT_EQ(first.pData, second.pData);
		buffer.release();
		EXPECT_EQ(popMsg4(buffer), 2U);
	}

	TEST_F(BipMsgBufferTest, EveryOperationLocksExactlyOnce) {
		gnd::buffer::IdleManager idleManager {};
		std::array<std::uint8_t, 64U> storage {};
		MessageBuffer buffer {storage, idleManager};
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 1U); // IdleGuard takes its bit
		RawMsg element {};

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 2U);
		EXPECT_TRUE(buffer.peek(element));
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 3U);
		buffer.release();
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 4U);
		EXPECT_FALSE(buffer.peek(element));
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 5U);
		EXPECT_EQ(buffer.used(), 0U);
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 6U);

		EXPECT_EQ(testsupport::criticalSectionStats().unlockCount, testsupport::criticalSectionStats().lockCount);
		EXPECT_EQ(testsupport::criticalSectionStats().depth, 0U);
	}

	// Pseudo-random sequence of push/pop against a reference queue, capacity not a power of two.
	TEST_F(BipMsgBufferTest, RandomSequenceMatchesReference) {
		std::array<std::uint8_t, 100U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};

		struct Expected final {
			gnd::TypeId typeId;
			std::uint32_t sequence;
			std::size_t recordSize;
		};
		std::deque<Expected> reference {};
		std::size_t referenceUsed {0U};
		std::size_t referencePeak {0U};

		std::uint32_t random {12345U};
		auto next = [&random]() {
			random = (random * 1103515245U) + 12345U;
			return (random >> 16U) & 0x7FFFU;
		};

		std::uint32_t sequence {0U};
		std::uint32_t pushed {0U};
		std::uint32_t popped {0U};
		std::uint32_t rejected {0U};
		for (std::uint32_t step {0U}; step < 20000U; ++step) {
			if ((next() % 3U) != 0U) {
				++sequence;
				bool stored {false};
				Expected expected {};
				switch (next() % 3U) {
					case 0U: {
						testmsg::Msg5 msg {};
						msg.bytes[0] = static_cast<std::uint8_t>(sequence);
						stored = pushMsg<config::ModuleId::ModuleA>(buffer, msg);
						expected = {gnd::TypeIdOf<testmsg::Msg5>::kValue, sequence & 0xFFU, kRecordSizeMsg5};
						break;
					}
					case 1U:
						stored = pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg12 {sequence, 0U, 0U});
						expected = {gnd::TypeIdOf<testmsg::Msg12>::kValue, sequence, kRecordSizeMsg12};
						break;
					default:
						stored = pushMsg<config::ModuleId::ModuleB>(buffer, testmsg::Msg24 {sequence, {}});
						expected = {gnd::TypeIdOf<testmsg::Msg24>::kValue, sequence, kRecordSizeMsg24};
						break;
				}
				if (stored) {
					++pushed;
					reference.push_back(expected);
					referenceUsed += expected.recordSize;
					referencePeak = std::max(referencePeak, referenceUsed);
				} else {
					++rejected;
					referencePeak = buffer.capacity() + 1U;
				}
				if ((step % 50U) == 0U) {
					ASSERT_EQ(buffer.takePeak(), referencePeak) << "step " << step;
					referencePeak = referenceUsed;
				}
			} else {
				RawMsg element {};
				bool const available {buffer.peek(element)};
				ASSERT_EQ(available, !reference.empty()) << "step " << step;
				if (available) {
					Expected const expected {reference.front()};
					reference.pop_front();
					referenceUsed -= expected.recordSize;
					ASSERT_EQ(element.typeId, expected.typeId) << "step " << step;
					std::uint32_t actual {0U};
					if (element.typeId == gnd::TypeIdOf<testmsg::Msg5>::kValue) {
						actual = read<testmsg::Msg5>(element).bytes[0];
					} else if (element.typeId == gnd::TypeIdOf<testmsg::Msg12>::kValue) {
						actual = read<testmsg::Msg12>(element).sequence;
					} else {
						actual = read<testmsg::Msg24>(element).sequence;
					}
					ASSERT_EQ(actual, expected.sequence) << "step " << step;
					buffer.release();
					++popped;
				}
			}
			ASSERT_EQ(buffer.used(), referenceUsed) << "step " << step;
			ASSERT_LE(buffer.used(), buffer.capacity());
		}
		// Plausibility: all paths were exercised
		EXPECT_GT(pushed, 1000U);
		EXPECT_GT(popped, 1000U);
		EXPECT_GT(rejected, 100U);
	}

	TEST(BipMsgBufferDeathTest, ReleaseWithoutPeekAsserts) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_DEATH(buffer.release(), assertPattern(gnd::GndAssertId::BufferReleaseWithoutPeek));
	}

	TEST(BipMsgBufferDeathTest, SecondReleaseAsserts) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U}));
		RawMsg element {};
		ASSERT_TRUE(buffer.peek(element));
		buffer.release();
		EXPECT_DEATH(buffer.release(), assertPattern(gnd::GndAssertId::BufferReleaseWithoutPeek));
	}

	TEST(BipMsgBufferDeathTest, MessageLargerThanStorageAsserts) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		testmsg::Msg100 const huge {1U, {}}; // Record 106 Bytes
		EXPECT_DEATH(static_cast<void>(pushMsg<config::ModuleId::ModuleA>(buffer, huge)),
		             assertPattern(gnd::GndAssertId::BufferMessageTooLarge));
	}

	TEST(BipMsgBufferDeathTest, ZeroCapacityAssertsOnFirstMessage) {
		std::array<std::uint8_t, 0U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		RawMsg element {};
		EXPECT_FALSE(buffer.peek(element));
		EXPECT_DEATH(static_cast<void>(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg1 {1U})),
		             assertPattern(gnd::GndAssertId::BufferMessageTooLarge));
	}
} // namespace
