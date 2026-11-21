// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>

#include <gtest/gtest.h>

#include "gnd/GndAsserts.h"
#include "gnd/internal/AssertHandler.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"
#include "support/AssertPattern.h"

namespace {
	using testsupport::assertPattern;

	TEST(AssertTest, TrueConditionDoesNothing) {
		gnd::gnd_assert(true, gnd::GndAssertId::BufferReleaseWithoutPeek);
		gnd::gnd_status_assert(true, config::ErrorId::TestErrorA);
		gnd::gnd_dispatcher_assert(true, config::ModuleId::ModuleA, gnd::TypeId {7U});
		gnd::internal::core_assert(true, config::ScopeId::TestScope, config::ModuleId::ModuleA,
		                                  config::SignalId::SignalX);
		SUCCEED();
	}

	TEST(AssertDeathTest, GndAssertReportsAssertIdInGndScope) {
		EXPECT_DEATH(gnd::gnd_assert(false, gnd::GndAssertId::BufferMessageTooLarge),
		             assertPattern(config::ScopeId::GndScope, 2U));
	}

	TEST(AssertDeathTest, GndStatusAssertReportsErrorIdInStatusScope) {
		EXPECT_DEATH(gnd::gnd_status_assert(false, config::ErrorId::TestErrorB),
		             assertPattern(config::ScopeId::GndStatusScope, 1001U));
	}

	TEST(AssertDeathTest, GndDispatcherAssertPacksReceiverAndTypeId) {
		// ModuleB = 0x0002 (oben), TypeId 0x0123 (unten) -> 0x00020123
		EXPECT_DEATH(
		    gnd::gnd_dispatcher_assert(false, config::ModuleId::ModuleB, gnd::TypeId {0x0123U}),
		    assertPattern(config::ScopeId::GndDispatcherScope, 0x00020123U));
	}

	TEST(AssertDeathTest, CoreAssertWithOneArgPassesScopeAndArg) {
		EXPECT_DEATH(gnd::internal::core_assert(false, config::ScopeId::TestScope, config::ErrorId::TestErrorB),
		             assertPattern(config::ScopeId::TestScope, 1001U));
	}

	TEST(AssertDeathTest, CoreAssertWithTwoArgsPacksHighAndLow16Bit) {
		// ModuleA = 0x0001 (oben), SignalX = 0x0042 (unten) -> 0x00010042
		EXPECT_DEATH(gnd::internal::core_assert(false, config::ScopeId::TestScope, config::ModuleId::ModuleA,
		                                               config::SignalId::SignalX),
		             assertPattern(config::ScopeId::TestScope, 0x00010042U));
	}

} // namespace
