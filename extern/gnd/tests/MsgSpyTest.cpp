// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <array>
#include <cstdint>
#include <string>
#include <type_traits>

#include <gtest/gtest.h>

#include "gnd/RawMsg.h"
#include "gnd/TypeId.h"

#include "TestMessages.h"
#include "support/MsgSpy.h"

namespace {
	using testsupport::MsgSpy;

	bool anyMsg4(testmsg::Msg4 const& /*msg*/) {
		return true;
	}

	/// Start of every failure message: expected receiver and typeId of Msg4.
	std::string expectedMsg4(config::ModuleId const receiver) {
		using ModuleIdType = std::underlying_type_t<config::ModuleId>;
		using TypeIdType = std::underlying_type_t<gnd::TypeId>;
		return "expected receiver " + std::to_string(static_cast<ModuleIdType>(receiver)) + ", typeId " +
		       std::to_string(static_cast<TypeIdType>(gnd::TypeIdOf<testmsg::Msg4>::kValue)) + ": ";
	}

	TEST(MsgSpyTest, EmptySpyHasNoMoreMsgs) {
		MsgSpy const spy {};
		EXPECT_TRUE(spy.verifyNoMoreMsgs());
	}

	TEST(MsgSpyTest, VerifiesRecordedMsg) {
		MsgSpy spy {};
		testmsg::Msg4 const msg {42U};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(msg));

		EXPECT_TRUE(spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA,
		                                          [](testmsg::Msg4 const& sent) { return sent.value == 42U; }));
		EXPECT_TRUE(spy.verifyNoMoreMsgs());
	}

	TEST(MsgSpyTest, RecordCopiesTheData) {
		MsgSpy spy {};
		testmsg::Msg4 msg {1U};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(msg));
		msg.value = 2U;

		EXPECT_TRUE(spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA,
		                                          [](testmsg::Msg4 const& sent) { return sent.value == 1U; }));
	}

	TEST(MsgSpyTest, VerifiesInSendingOrder) {
		MsgSpy spy {};
		testmsg::Msg4 const first {1U};
		testmsg::Msg12 const second {2U, 3U, 4U};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(first));
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleB>(second));

		EXPECT_FALSE(spy.verifyNoMoreMsgs());
		EXPECT_TRUE(spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA,
		                                          [](testmsg::Msg4 const& sent) { return sent.value == 1U; }));
		EXPECT_TRUE(spy.verifyNext<testmsg::Msg12>(config::ModuleId::ModuleB,
		                                           [](testmsg::Msg12 const& sent) { return sent.sequence == 2U; }));
		EXPECT_TRUE(spy.verifyNoMoreMsgs());
	}

	TEST(MsgSpyTest, FailsWhenNoMessageLeft) {
		MsgSpy spy {};
		::testing::AssertionResult const result {spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA, anyMsg4)};
		EXPECT_FALSE(result);
		EXPECT_EQ(std::string {result.message()}, expectedMsg4(config::ModuleId::ModuleA) + "no message left");
	}

	TEST(MsgSpyTest, FailsOnWrongReceiver) {
		MsgSpy spy {};
		testmsg::Msg4 const msg {0U};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleB>(msg));

		::testing::AssertionResult const result {spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA, anyMsg4)};
		EXPECT_FALSE(result);
		EXPECT_EQ(std::string {result.message()}, expectedMsg4(config::ModuleId::ModuleA) + "actual receiver 2");
	}

	TEST(MsgSpyTest, FailsOnWrongTypeId) {
		MsgSpy spy {};
		testmsg::Msg12 const msg {};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(msg));

		using TypeIdType = std::underlying_type_t<gnd::TypeId>;
		::testing::AssertionResult const result {spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA, anyMsg4)};
		EXPECT_FALSE(result);
		EXPECT_EQ(std::string {result.message()},
		          expectedMsg4(config::ModuleId::ModuleA) + "actual typeId " +
		              std::to_string(static_cast<TypeIdType>(gnd::TypeIdOf<testmsg::Msg12>::kValue)));
	}

	TEST(MsgSpyTest, FailsOnWrongSize) {
		MsgSpy spy {};
		std::array<std::uint8_t, 4U> const payload {};
		spy.record(gnd::RawMsg {config::ModuleId::ModuleA, gnd::TypeIdOf<testmsg::Msg4>::kValue, 3U,
		                               payload.data()});

		::testing::AssertionResult const result {spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA, anyMsg4)};
		EXPECT_FALSE(result);
		EXPECT_EQ(std::string {result.message()},
		          expectedMsg4(config::ModuleId::ModuleA) + "actual size 3 (expected 4)");
	}

	TEST(MsgSpyTest, FailsOnPredicate) {
		MsgSpy spy {};
		testmsg::Msg4 const msg {1U};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(msg));

		::testing::AssertionResult const result {spy.verifyNext<testmsg::Msg4>(
		    config::ModuleId::ModuleA, [](testmsg::Msg4 const& sent) { return sent.value == 2U; })};
		EXPECT_FALSE(result);
		EXPECT_EQ(std::string {result.message()}, expectedMsg4(config::ModuleId::ModuleA) + "predicate failed");
	}

	TEST(MsgSpyTest, FailedVerifyRemovesTheMessage) {
		MsgSpy spy {};
		testmsg::Msg4 const first {1U};
		testmsg::Msg4 const second {2U};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(first));
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(second));

		EXPECT_FALSE(spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleB, anyMsg4));
		EXPECT_TRUE(spy.verifyNext<testmsg::Msg4>(config::ModuleId::ModuleA,
		                                          [](testmsg::Msg4 const& sent) { return sent.value == 2U; }));
		EXPECT_TRUE(spy.verifyNoMoreMsgs());
	}

	TEST(MsgSpyTest, NoMoreMsgsReportsCount) {
		MsgSpy spy {};
		testmsg::Msg4 const msg {0U};
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(msg));
		spy.record(gnd::makeRawMsg<config::ModuleId::ModuleA>(msg));

		::testing::AssertionResult const result {spy.verifyNoMoreMsgs()};
		EXPECT_FALSE(result);
		EXPECT_EQ(std::string {result.message()}, "2 message(s) left");
	}
} // namespace
