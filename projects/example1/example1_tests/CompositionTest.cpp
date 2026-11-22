// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of the context compositions (ApplicationHighPrio, ApplicationLowPrio) and of the Application.
//
// Test coverage strategy - every layer is tested once, in isolation:
// - ModulesTest: module behaviour. Messages are delivered through the generated handleRawMsg() (testpsal::deliver),
//   so every case of MsgDispatch.cpp (TypeId -> handleMsg overload) is covered there.
// - CompositionTest (this file): only the routing of a composition (ModuleId -> module) and of the Application
//   (ModuleId range -> context). Because the layer below is
//   already tested, one message per receiver case and one timeout per timeout case are enough, plus the default
//   case (unknown receiver) and the full buffer.
//
// The compositions are tested with the real modules: no module interfaces and no mock modules are needed. What a
// module received is observed through its effects on the test PSAL (sent messages, serial output, LED toggles).
//
// Not reachable from outside: the default case of route(TimeoutElement). Only the composition's own modules start
// timers, and they only use their own ModuleId.

#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/timer/Tick.h"
#include "minerva/DriverMsgs.h"

#include "app/AppAsserts.h"
#include "app/app/Application.h"
#include "app/app/ApplicationHighPrio.h"
#include "app/app/ApplicationLowPrio.h"
#include "app/kojin/KojinAsserts.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/ButtonModule.h"
#include "app/modules/LedModule.h"

#include "support/AssertPattern.h"
#include "support/TestPsal.h"

namespace {
	using minerva::InputChanged;

	std::string appAssertPattern(app::AppAssertId const assertId) {
		return testsupport::assertPattern(config::ScopeId::AppScope, static_cast<std::uint32_t>(assertId));
	}

	std::string kojinAssertPattern(kojin::KojinAssertId const assertId) {
		return testsupport::assertPattern(config::ScopeId::KojinScope, static_cast<std::uint32_t>(assertId));
	}

	class CompositionTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}
	};

	// --- ApplicationLowPrio ----------------------------------------------------------------------------------------

	TEST_F(CompositionTest, LowPrioRoutesMsgToLedModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationLowPrio modules {idleManager};
		messages::ButtonClicked const msg {0U};
		modules.push(gnd::makeRawMsg<config::ModuleId::LedModule>(msg));
		modules.work(gnd::timer::getTick());

		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::BlinkIntervalChanged>(
		    config::ModuleId::ConsoleModule, [](messages::BlinkIntervalChanged const& sent) {
			    return sent.intervalMs == app::LedModule::kFastIntervalMs;
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(CompositionTest, LowPrioRoutesMsgToConsoleModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationLowPrio modules {idleManager};
		messages::BlinkIntervalChanged const msg {250U};
		modules.push(gnd::makeRawMsg<config::ModuleId::ConsoleModule>(msg));
		modules.work(gnd::timer::getTick());

		EXPECT_EQ(testpsal::state().serialOutput, "LED interval: 250 ms\r\n");
	}

	TEST_F(CompositionTest, LowPrioRoutesTimeoutToLedModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationLowPrio modules {idleManager};
		modules.start();
		testpsal::advanceTick(app::LedModule::kSlowIntervalMs);
		modules.work(gnd::timer::getTick());

		EXPECT_EQ(testpsal::state().ledToggles, 1U);
	}

	TEST(CompositionDeathTest, LowPrioRejectsUnknownReceiver) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationLowPrio modules {idleManager};
		InputChanged const msg {0U, true};
		modules.push(gnd::makeRawMsg<config::ModuleId::ButtonModule>(msg)); // high-priority module
		EXPECT_DEATH(modules.work(gnd::timer::getTick()),
		             kojinAssertPattern(kojin::KojinAssertId::UnknownReceiver));
	}

	TEST(CompositionDeathTest, LowPrioAssertsOnFullBuffer) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationLowPrio modules {idleManager};
		messages::SetBlinkInterval const msg {100U};
		EXPECT_DEATH(
		    {
			    for (std::uint32_t i {0U}; i < 1000U; ++i) {
				    modules.push(gnd::makeRawMsg<config::ModuleId::LedModule>(msg));
			    }
		    },
		    appAssertPattern(app::AppAssertId::BufferFull));
	}

	// --- ApplicationHighPrio ---------------------------------------------------------------------------------------

	TEST_F(CompositionTest, HighPrioRoutesMsgAndTimeoutToButtonModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		InputChanged const msg {0U, true};
		modules.push(gnd::makeRawMsg<config::ModuleId::ButtonModule>(msg));
		modules.work(gnd::timer::getTick()); // message starts the debounce timer
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());

		testpsal::advanceTick(app::ButtonModule::kDebounceTime);
		modules.work(gnd::timer::getTick()); // timeout sends the click

		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::ButtonClicked>(
		    config::ModuleId::LedModule, [](messages::ButtonClicked const& sent) { return sent.buttonIndex == 0U; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(CompositionTest, HighPrioRoutesMsgToHighPrioTextModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		messages::PrintHighPrioText const msg {};
		modules.push(gnd::makeRawMsg<config::ModuleId::HighPrioTextModule>(msg));
		modules.work(gnd::timer::getTick());

		EXPECT_EQ(testpsal::state().serialOutput, app::HighPrioTextModule::kText);
	}

	TEST(CompositionDeathTest, HighPrioRejectsUnknownReceiver) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		messages::ButtonClicked const msg {0U};
		modules.push(gnd::makeRawMsg<config::ModuleId::LedModule>(msg)); // low-priority module
		EXPECT_DEATH(modules.work(gnd::timer::getTick()),
		             kojinAssertPattern(kojin::KojinAssertId::UnknownReceiver));
	}

	TEST(CompositionDeathTest, HighPrioAssertsOnFullBuffer) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		InputChanged const msg {0U, true};
		EXPECT_DEATH(
		    {
			    for (std::uint32_t i {0U}; i < 1000U; ++i) {
				    modules.push(gnd::makeRawMsg<config::ModuleId::ButtonModule>(msg));
			    }
		    },
		    appAssertPattern(app::AppAssertId::BufferFull));
	}

	// --- Application -------------------------------------------------------------------------------------------

	TEST_F(CompositionTest, ApplicationRoutesHighPrioReceiverToHighPrioContext) {
		app::Application application {};
		InputChanged const msg {0U, true};
		application.push(gnd::makeRawMsg<config::ModuleId::ButtonModule>(msg));

		EXPECT_FALSE(application.isHighPrioIdle());
		EXPECT_TRUE(application.isLowPrioIdle());
	}

	TEST_F(CompositionTest, ApplicationReportsIdlePerContext) {
		app::Application application {};
		EXPECT_TRUE(application.isHighPrioIdle());
		EXPECT_TRUE(application.isLowPrioIdle());

		InputChanged const highPrioMsg {0U, true};
		application.push(gnd::makeRawMsg<config::ModuleId::ButtonModule>(highPrioMsg));
		EXPECT_FALSE(application.isHighPrioIdle());
		EXPECT_TRUE(application.isLowPrioIdle());

		messages::ButtonClicked const lowPrioMsg {0U};
		application.push(gnd::makeRawMsg<config::ModuleId::LedModule>(lowPrioMsg));
		application.workHighPrio();
		EXPECT_TRUE(application.isHighPrioIdle());
		EXPECT_FALSE(application.isLowPrioIdle());

		application.work();
		EXPECT_TRUE(application.isLowPrioIdle());
	}

	TEST_F(CompositionTest, ApplicationRoutesLowPrioReceiverToLowPrioContext) {
		app::Application application {};
		messages::ButtonClicked const msg {0U};
		application.push(gnd::makeRawMsg<config::ModuleId::LedModule>(msg));
		EXPECT_TRUE(application.isHighPrioIdle());
		EXPECT_FALSE(application.isLowPrioIdle());
		application.work();

		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::BlinkIntervalChanged>(
		    config::ModuleId::ConsoleModule, [](messages::BlinkIntervalChanged const& sent) {
			    return sent.intervalMs == app::LedModule::kFastIntervalMs;
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST(CompositionDeathTest, ApplicationRejectsReceiverOutsideRanges) {
		app::Application application {};
		messages::ButtonClicked const msg {0U};
		gnd::RawMsg const rawMsg {config::ModuleId::None, gnd::TypeIdOf<messages::ButtonClicked>::kValue,
		                                 static_cast<std::uint16_t>(sizeof(msg)), &msg};
		EXPECT_DEATH(application.push(rawMsg), appAssertPattern(app::AppAssertId::UnknownReceiver));
	}
} // namespace
