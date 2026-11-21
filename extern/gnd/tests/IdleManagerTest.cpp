// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

#include <gtest/gtest.h>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleGuard.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"
#include "gnd/buffer/SignalBuffer.h"

#include "TestMessages.h"
#include "support/AssertPattern.h"
#include "support/PushMsg.h"

namespace {
	using gnd::RawMsg;
	using gnd::buffer::IdleGuard;
	using gnd::buffer::IdleManager;
	using gnd::buffer::MessageBuffer;
	using gnd::buffer::SignalBuffer;
	using gnd::buffer::SignalElement;
	using testsupport::pushMsg;

	static_assert(!std::is_copy_constructible_v<IdleGuard>, "IdleGuard must not be copyable");
	static_assert(!std::is_move_constructible_v<IdleGuard>, "IdleGuard must not be movable");
	static_assert(!std::is_copy_constructible_v<IdleManager>, "IdleManager must not be copyable");
	static_assert(!std::is_move_constructible_v<IdleManager>, "IdleManager must not be movable");

	constexpr std::size_t kMaxGuards {32U};

	// --- IdleManager and IdleGuard -----------------------------------------------------------------------------

	TEST(IdleManagerTest, NewGuardIsIdle) {
		IdleManager manager {};
		IdleGuard const guard {manager};
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, BusyUntilSetIdle) {
		IdleManager manager {};
		IdleGuard guard {manager};
		guard.setBusy();
		EXPECT_FALSE(manager.areAllIdle());
		guard.setIdle();
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, SetBusyAndSetIdleAreIdempotent) {
		IdleManager manager {};
		IdleGuard guard {manager};
		guard.setBusy();
		guard.setBusy();
		guard.setIdle();
		EXPECT_TRUE(manager.areAllIdle());
		guard.setIdle();
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, GuardsAreIndependent) {
		IdleManager manager {};
		IdleGuard first {manager};
		IdleGuard second {manager};
		first.setBusy();
		second.setBusy();
		first.setIdle();
		EXPECT_FALSE(manager.areAllIdle());
		second.setIdle();
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, ManagersAreIndependent) {
		IdleManager highPrio {};
		IdleManager lowPrio {};
		IdleGuard highPrioGuard {highPrio};
		IdleGuard const lowPrioGuard {lowPrio};
		highPrioGuard.setBusy();
		EXPECT_FALSE(highPrio.areAllIdle());
		EXPECT_TRUE(lowPrio.areAllIdle());
	}

	TEST(IdleManagerTest, DestroyingBusyGuardClearsItsBit) {
		IdleManager manager {};
		{
			IdleGuard guard {manager};
			guard.setBusy();
			EXPECT_FALSE(manager.areAllIdle());
		}
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, FreedBitIsReused) {
		IdleManager manager {};
		std::array<std::optional<IdleGuard>, kMaxGuards> guards {};
		for (std::optional<IdleGuard>& guard : guards) {
			guard.emplace(manager);
		}
		guards[5U].reset();
		guards[5U].emplace(manager); // would assert if the freed bit were not reused
		guards[5U]->setBusy();
		EXPECT_FALSE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, LimitIsPerManager) {
		IdleManager first {};
		IdleManager second {};
		std::array<std::optional<IdleGuard>, kMaxGuards> guards {};
		for (std::optional<IdleGuard>& guard : guards) {
			guard.emplace(first);
		}
		IdleGuard const another {second}; // a 33rd guard is fine with another manager
		EXPECT_TRUE(first.areAllIdle());
	}

	void createGuards33() {
		IdleManager manager {};
		std::array<std::optional<IdleGuard>, kMaxGuards + 1U> guards {};
		for (std::optional<IdleGuard>& guard : guards) {
			guard.emplace(manager);
		}
	}

	TEST(IdleManagerDeathTest, MoreThan32GuardsAssert) {
		EXPECT_DEATH(createGuards33(), testsupport::assertPattern(gnd::GndAssertId::IdleGuardExhausted));
	}

	// --- Buffers -----------------------------------------------------------------------------------------------

	TEST(IdleManagerTest, MessageBufferIsBusyWhileItHoldsMessages) {
		IdleManager manager {};
		std::array<std::uint8_t, 64U> storage {};
		MessageBuffer buffer {storage, manager};
		RawMsg rawMsg {};

		static_cast<void>(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		static_cast<void>(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U}));
		EXPECT_FALSE(manager.areAllIdle());

		ASSERT_TRUE(buffer.peek(rawMsg));
		buffer.release();
		EXPECT_FALSE(manager.areAllIdle()); // one message left

		ASSERT_TRUE(buffer.peek(rawMsg));
		EXPECT_FALSE(manager.areAllIdle()); // peeked, not yet released
		buffer.release();
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, FullMessageBufferStaysBusy) {
		IdleManager manager {};
		std::array<std::uint8_t, 10U> storage {}; // exactly one Msg4 record
		MessageBuffer buffer {storage, manager};
		static_cast<void>(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		static_cast<void>(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {2U})); // Full
		EXPECT_FALSE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, DestroyingNonEmptyMessageBufferClearsBusy) {
		IdleManager manager {};
		{
			std::array<std::uint8_t, 64U> storage {};
			MessageBuffer buffer {storage, manager};
			static_cast<void>(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
			EXPECT_FALSE(manager.areAllIdle());
		}
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, SignalBufferIsBusyWhileItHoldsSignals) {
		IdleManager manager {};
		std::array<SignalElement, 4U> storage {};
		SignalBuffer buffer {storage, manager};
		SignalElement element {};

		static_cast<void>(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));
		static_cast<void>(buffer.push(config::ModuleId::ModuleB, config::SignalId::SignalY));
		EXPECT_FALSE(manager.areAllIdle());

		ASSERT_TRUE(buffer.pop(element));
		EXPECT_FALSE(manager.areAllIdle()); // one signal left
		ASSERT_TRUE(buffer.pop(element));
		EXPECT_TRUE(manager.areAllIdle());
	}

	TEST(IdleManagerTest, BusyBuffersAreIndependent) {
		IdleManager manager {};
		std::array<std::uint8_t, 64U> msgStorage {};
		MessageBuffer msgBuffer {msgStorage, manager};
		std::array<SignalElement, 4U> signalStorage {};
		SignalBuffer signalBuffer {signalStorage, manager};
		RawMsg rawMsg {};
		SignalElement element {};

		static_cast<void>(pushMsg<config::ModuleId::ModuleA>(msgBuffer, testmsg::Msg4 {1U}));
		static_cast<void>(signalBuffer.push(config::ModuleId::ModuleA, config::SignalId::SignalX));

		ASSERT_TRUE(msgBuffer.peek(rawMsg));
		msgBuffer.release();
		EXPECT_FALSE(manager.areAllIdle()); // signal buffer still busy

		ASSERT_TRUE(signalBuffer.pop(element));
		EXPECT_TRUE(manager.areAllIdle());
	}
} // namespace
