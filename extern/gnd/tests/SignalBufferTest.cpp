// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <type_traits>

#include <gtest/gtest.h>

#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/SignalBuffer.h"

#include "support/CriticalSectionMock.h"

namespace {
	using gnd::buffer::IdleManager;
	using gnd::buffer::SignalBuffer;
	using gnd::buffer::SignalElement;

	static_assert(!std::is_copy_constructible_v<SignalBuffer>, "SignalBuffer must not be copyable");
	static_assert(!std::is_move_constructible_v<SignalBuffer>, "SignalBuffer must not be movable");

	SignalElement popSignal(SignalBuffer& buffer) {
		SignalElement element {};
		EXPECT_TRUE(buffer.pop(element));
		return element;
	}

	class SignalBufferTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testsupport::resetCriticalSectionStats();
		}
	};

	TEST_F(SignalBufferTest, NewBufferIsEmpty) {
		std::array<SignalElement, 4U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		SignalElement element {};
		EXPECT_FALSE(buffer.pop(element));
		EXPECT_EQ(buffer.used(), 0U);
		EXPECT_EQ(buffer.capacity(), 4U);
	}

	TEST_F(SignalBufferTest, PushPopRoundTrip) {
		std::array<SignalElement, 4U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleB, config::SignalId::SignalY));

		SignalElement element {};
		ASSERT_TRUE(buffer.pop(element));
		EXPECT_EQ(element.receiver, config::ModuleId::ModuleB);
		EXPECT_EQ(element.signal, config::SignalId::SignalY);

		EXPECT_FALSE(buffer.pop(element));
		EXPECT_EQ(buffer.used(), 0U);
	}

	TEST_F(SignalBufferTest, FifoOrder) {
		std::array<SignalElement, 4U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		static_cast<void>(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		static_cast<void>(buffer.push(config::ModuleId::ModuleB, config::SignalId::SignalY));
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalX);
		static_cast<void>(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalZ));
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalY);
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalZ);
	}

	TEST_F(SignalBufferTest, TakePeakReturnsHighestFillLevel) {
		std::array<SignalElement, 4U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		EXPECT_EQ(buffer.takePeak(), 0U);
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		static_cast<void>(popSignal(buffer));
		static_cast<void>(popSignal(buffer));
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_EQ(buffer.takePeak(), 2U); // the highest level, not the current one
	}

	TEST_F(SignalBufferTest, TakePeakEqualsCapacityWhenExactlyFull) {
		std::array<SignalElement, 2U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalY));
		EXPECT_EQ(buffer.takePeak(), buffer.capacity());
	}

	TEST_F(SignalBufferTest, OverflowSetsPeakAboveCapacity) {
		std::array<SignalElement, 2U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalY));
		EXPECT_FALSE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalZ));
		static_cast<void>(popSignal(buffer));
		EXPECT_EQ(buffer.takePeak(), buffer.capacity() + 1U); // stays visible until taken
	}

	TEST_F(SignalBufferTest, TakePeakRestartsFromCurrentFillLevel) {
		std::array<SignalElement, 4U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalY));
		static_cast<void>(popSignal(buffer));
		EXPECT_EQ(buffer.takePeak(), 2U);
		EXPECT_EQ(buffer.takePeak(), 1U); // not 0: one signal is still in the buffer
	}

	TEST_F(SignalBufferTest, FullRejectsAndKeepsContent) {
		std::array<SignalElement, 3U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalY));
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalZ));
		EXPECT_FALSE(buffer.push(config::ModuleId::ModuleB, config::SignalId::SignalX));
		EXPECT_EQ(buffer.used(), 3U);
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalX);
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalY);
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalZ);
	}

	TEST_F(SignalBufferTest, WrapsAround) {
		std::array<SignalElement, 3U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		static_cast<void>(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		static_cast<void>(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalY));
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalX);
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalY); // Leseindex steht jetzt auf 2
		static_cast<void>(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalZ)); // Index 2
		static_cast<void>(buffer.push(config::ModuleId::ModuleB, config::SignalId::SignalX)); // Index 0
		static_cast<void>(buffer.push(config::ModuleId::ModuleB, config::SignalId::SignalY)); // Index 1
		EXPECT_FALSE(buffer.push(config::ModuleId::ModuleB, config::SignalId::SignalZ));

		SignalElement const first {popSignal(buffer)};
		EXPECT_EQ(first.receiver, config::ModuleId::ModuleA);
		EXPECT_EQ(first.signal, config::SignalId::SignalZ);
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalX);
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalY);
		EXPECT_EQ(buffer.used(), 0U);
	}

	TEST_F(SignalBufferTest, CapacityOfOne) {
		std::array<SignalElement, 1U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_FALSE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalY));
		EXPECT_EQ(popSignal(buffer).signal, config::SignalId::SignalX);
	}

	TEST_F(SignalBufferTest, PopOnEmptyBufferLeavesElementUnchanged) {
		std::array<SignalElement, 4U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		SignalElement element {config::ModuleId::ModuleB, config::SignalId::SignalZ};
		EXPECT_FALSE(buffer.pop(element));
		EXPECT_EQ(element.receiver, config::ModuleId::ModuleB);
		EXPECT_EQ(element.signal, config::SignalId::SignalZ);
	}

	TEST_F(SignalBufferTest, EveryOperationLocksExactlyOnce) {
		gnd::buffer::IdleManager idleManager {};
		std::array<SignalElement, 4U> storage {};
		SignalBuffer buffer {storage, idleManager};
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 1U); // IdleGuard takes its bit
		SignalElement element {};

		static_cast<void>(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 2U);
		EXPECT_TRUE(buffer.pop(element));
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 3U);
		EXPECT_FALSE(buffer.pop(element));
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 4U);
		EXPECT_EQ(buffer.used(), 0U);
		EXPECT_EQ(testsupport::criticalSectionStats().lockCount, 5U);

		EXPECT_EQ(testsupport::criticalSectionStats().unlockCount, testsupport::criticalSectionStats().lockCount);
		EXPECT_EQ(testsupport::criticalSectionStats().depth, 0U);
	}

	// Pseudo-random sequence of push/pop against a reference queue.
	TEST_F(SignalBufferTest, RandomSequenceMatchesReference) {
		std::array<SignalElement, 7U> storage {};
		IdleManager bufferIdleManager {};
		SignalBuffer buffer {storage, bufferIdleManager};
		std::deque<config::SignalId> reference {};
		std::array<config::SignalId, 3U> const signals {
		    {config::SignalId::SignalX, config::SignalId::SignalY, config::SignalId::SignalZ}};

		std::uint32_t random {4711U};
		auto next = [&random]() {
			random = (random * 1103515245U) + 12345U;
			return (random >> 16U) & 0x7FFFU;
		};

		std::uint32_t rejected {0U};
		std::size_t referencePeak {0U};
		for (std::uint32_t step {0U}; step < 10000U; ++step) {
			if ((next() % 2U) == 0U) {
				config::SignalId const signal {signals[next() % 3U]};
				if (buffer.push(config::ModuleId::ModuleA, signal)) {
					reference.push_back(signal);
					referencePeak = std::max(referencePeak, reference.size());
				} else {
					ASSERT_EQ(reference.size(), buffer.capacity()) << "step " << step;
					++rejected;
					referencePeak = buffer.capacity() + 1U;
				}
				if ((step % 50U) == 0U) {
					ASSERT_EQ(buffer.takePeak(), referencePeak) << "step " << step;
					referencePeak = reference.size();
				}
			} else {
				SignalElement element {};
				bool const available {buffer.pop(element)};
				ASSERT_EQ(available, !reference.empty()) << "step " << step;
				if (available) {
					ASSERT_EQ(element.signal, reference.front()) << "step " << step;
					reference.pop_front();
				}
			}
			ASSERT_EQ(buffer.used(), reference.size()) << "step " << step;
		}
		EXPECT_GT(rejected, 10U);
	}

} // namespace
