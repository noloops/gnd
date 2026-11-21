// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include "gnd/Dispatch.h"
#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"
#include "gnd/buffer/SignalBuffer.h"
#include "gnd/timer/TimeoutElement.h"
#include "gnd/timer/Timer.h"

#include "TestMessages.h"
#include "TestModules.h"
#include "support/AssertPattern.h"
#include "support/PushMsg.h"

namespace {
	using gnd::buffer::IdleManager;
	using gnd::RawMsg;
	using gnd::buffer::MessageBuffer;
	using testmodule::ModuleA;
	using testmodule::ModuleB;
	using testsupport::dispatcherAssertPattern;
	using testsupport::pushMsg;

	// Stands in for the switch on the TypeId that an application has per module (written by hand or generated).
	// Only the messages these tests send; both test modules handle them.
	template <typename TModule>
	void handleRawMsg(TModule& module, RawMsg const& rawMsg) {
		switch (rawMsg.typeId) {
			case gnd::TypeIdOf<testmsg::Msg4>::kValue:
				gnd::dispatch<testmsg::Msg4>(rawMsg, module);
				break;
			case gnd::TypeIdOf<testmsg::Msg12>::kValue:
				gnd::dispatch<testmsg::Msg12>(rawMsg, module);
				break;
			default:
				ADD_FAILURE() << "unexpected TypeId " << static_cast<std::uint32_t>(rawMsg.typeId);
				break;
		}
	}

	// This is what the consumer looks like in the application: take the element from the buffer and pass it
	// to the switch of the module, which calls dispatch<T>().
	template <typename TModule>
	void processOne(MessageBuffer& buffer, TModule& module) {
		RawMsg element {};
		if (buffer.peek(element)) {
			handleRawMsg(module, element);
			buffer.release();
		}
	}

	TEST(DispatchTest, CallsMatchingHandler) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		ModuleA module {};

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg12 {1U, 2U, 3U}));
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {77U})); // 28 of 64

		processOne(buffer, module);
		EXPECT_EQ(module.m_calls, 1U);
		EXPECT_EQ(module.m_lastMsg12Sum, 6U);

		processOne(buffer, module);
		EXPECT_EQ(module.m_calls, 2U);
		EXPECT_EQ(module.m_lastMsg4, 77U);
		EXPECT_EQ(buffer.used(), 0U);
	}

	TEST(DispatchTest, UnbufferedMessageTakesSamePath) {
		ModuleA module {};
		testmsg::Msg12 const msg {10U, 20U, 30U};
		handleRawMsg(module, gnd::makeRawMsg<config::ModuleId::ModuleA>(msg)); // without a buffer
		EXPECT_EQ(module.m_calls, 1U);
		EXPECT_EQ(module.m_lastMsg12Sum, 60U);
	}

	TEST(DispatchTest, RawMsgCanBeForwardedToAnotherBuffer) {
		std::array<std::uint8_t, 64U> firstStorage {};
		std::array<std::uint8_t, 64U> secondStorage {};
		IdleManager firstIdleManager {};
		MessageBuffer first {firstStorage, firstIdleManager};
		IdleManager secondIdleManager {};
		MessageBuffer second {secondStorage, secondIdleManager};
		ModuleB module {};

		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleB>(first, testmsg::Msg4 {42U}));
		RawMsg rawMsg {};
		ASSERT_TRUE(first.peek(rawMsg));
		EXPECT_TRUE(second.push(rawMsg)); // forwarding without type knowledge (double buffering)
		first.release();

		processOne(second, module);
		EXPECT_EQ(module.m_lastMsg4, 42U);
	}

	TEST(DispatchTest, TimeoutCallsHandleTimeout) {
		using RetryTimer = gnd::timer::Timer<7U>;
		ModuleA module {};
		gnd::timer::TimeoutElement const element {config::ModuleId::ModuleA, RetryTimer::kId};
		gnd::dispatch(element, module);
		EXPECT_EQ(module.m_calls, 1U);
		EXPECT_EQ(module.m_lastTimerId, RetryTimer::kId);
	}

	TEST(DispatchTest, SignalCallsHandleSignal) {
		std::array<gnd::buffer::SignalElement, 2U> storage {};
		gnd::buffer::IdleManager bufferIdleManager {};
		gnd::buffer::SignalBuffer buffer {storage, bufferIdleManager};
		ModuleA module {};

		EXPECT_TRUE(buffer.push(config::ModuleId::ModuleA, config::SignalId::SignalY));
		gnd::buffer::SignalElement element {};
		ASSERT_TRUE(buffer.pop(element));
		gnd::dispatch(element, module);
		EXPECT_EQ(module.m_calls, 1U);
		EXPECT_EQ(module.m_lastSignal, config::SignalId::SignalY);
	}

	TEST(DispatchDeathTest, TypeMismatchAsserts) {
		std::array<std::uint8_t, 64U> storage {};
		IdleManager bufferIdleManager {};
		MessageBuffer buffer {storage, bufferIdleManager};
		ModuleA module {};
		EXPECT_TRUE(pushMsg<config::ModuleId::ModuleA>(buffer, testmsg::Msg4 {1U}));
		RawMsg element {};
		ASSERT_TRUE(buffer.peek(element));
		EXPECT_DEATH(gnd::dispatch<testmsg::Msg12>(element, module),
		             dispatcherAssertPattern(config::ModuleId::ModuleA, gnd::TypeIdOf<testmsg::Msg4>::kValue));
	}

	TEST(DispatchDeathTest, SizeMismatchAsserts) {
		std::array<std::uint8_t, 4U> payload {};
		RawMsg const element {config::ModuleId::ModuleA, gnd::TypeIdOf<testmsg::Msg4>::kValue, 3U,
		                      payload.data()};
		ModuleA module {};
		EXPECT_DEATH(gnd::dispatch<testmsg::Msg4>(element, module),
		             dispatcherAssertPattern(config::ModuleId::ModuleA, gnd::TypeIdOf<testmsg::Msg4>::kValue));
	}
} // namespace
