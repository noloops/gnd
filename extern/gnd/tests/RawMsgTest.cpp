// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include "gnd/RawMsg.h"

#include "TestMessages.h"

namespace {
	using gnd::RawMsg;

	// makeRawMsg() only accepts named objects, not temporaries.
	template <typename T, typename = void>
	struct CanMakeRawMsg : std::false_type {};

	template <typename T>
	struct CanMakeRawMsg<T, std::void_t<decltype(gnd::makeRawMsg<config::ModuleId::ModuleA>(std::declval<T>()))>>
	    : std::true_type {};

	static_assert(CanMakeRawMsg<testmsg::Msg4 const&>::value, "lvalue is accepted");
	static_assert(CanMakeRawMsg<testmsg::Msg4&>::value, "non-const lvalue is accepted");
	static_assert(!CanMakeRawMsg<testmsg::Msg4>::value, "temporary is rejected");
	static_assert(!CanMakeRawMsg<testmsg::Msg4 const>::value, "const temporary is rejected");

	TEST(RawMsgTest, DefaultIsEmpty) {
		RawMsg const rawMsg {};
		EXPECT_EQ(rawMsg.typeId, gnd::TypeId {});
		EXPECT_EQ(rawMsg.size, 0U);
		EXPECT_EQ(rawMsg.pData, nullptr);
	}

	TEST(RawMsgTest, MakeRawMsgDescribesMessage) {
		testmsg::Msg12 const msg {1U, 2U, 3U};
		RawMsg const rawMsg {gnd::makeRawMsg<config::ModuleId::ModuleB>(msg)};
		EXPECT_EQ(rawMsg.receiver, config::ModuleId::ModuleB);
		EXPECT_EQ(rawMsg.typeId, gnd::TypeIdOf<testmsg::Msg12>::kValue);
		EXPECT_EQ(rawMsg.size, sizeof(testmsg::Msg12));
		EXPECT_EQ(rawMsg.pData, &msg); // view of the message, not a copy
	}
} // namespace
