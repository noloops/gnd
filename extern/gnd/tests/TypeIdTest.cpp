// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>
#include <type_traits>

#include <gtest/gtest.h>

#include "gnd/TypeId.h"

#include "TestMessages.h"

namespace {
	using gnd::TypeId;
	using gnd::TypeIdOf;

	static_assert(std::is_enum_v<TypeId>, "TypeId is an opaque enum");
	static_assert(sizeof(TypeId) == sizeof(std::uint16_t), "TypeId is 16 bit");
	// The IDs themselves are assigned by the product (config/TypeIds.h); only their properties are checked here.
	static_assert(TypeIdOf<testmsg::Msg4>::kValue != TypeId {}, "registered id is not 0");
	static_assert(TypeIdOf<testmsg::Msg100>::kValue != TypeId {}, "registered id is not 0");
	static_assert(TypeIdOf<testmsg::Msg4>::kValue != TypeIdOf<testmsg::Msg5>::kValue, "different ids");

	TEST(TypeIdTest, ValueFromListInitialization) {
		constexpr TypeId kTypeId {12U};
		EXPECT_EQ(static_cast<std::uint16_t>(kTypeId), 12U);
	}

	TEST(TypeIdTest, UsableInSwitch) {
		TypeId const typeId {TypeIdOf<testmsg::Msg5>::kValue};
		bool matched {false};
		switch (typeId) {
			case TypeIdOf<testmsg::Msg4>::kValue:
				break;
			case TypeIdOf<testmsg::Msg5>::kValue:
				matched = true;
				break;
			default:
				break;
		}
		EXPECT_TRUE(matched);
	}
} // namespace
