// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include "gnd/timer/TimeoutManager.h"
#include "minerva/DriverMsgs.h"

#include "app/kojin/KojinAsserts.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/ButtonModule.h"
#include "app/modules/ConsoleModule.h"
#include "app/modules/HighPrioTextModule.h"
#include "app/modules/LedModule.h"

#include "support/AssertPattern.h"
#include "support/TestPsal.h"

namespace {
	using minerva::InputChanged;
	using minerva::SerialRx;
	using gnd::timer::TimeoutManager;

	class ModulesTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}
	};

	// --- ButtonModule ------------------------------------------------------------------------------------------

	TEST_F(ModulesTest, ButtonCleanPressSendsClickAfterDebounce) {
		TimeoutManager timeoutManager {};
		app::ButtonModule button {timeoutManager};

		testpsal::deliver<config::ModuleId::ButtonModule>(button, InputChanged {0U, true});
		testpsal::advanceTick(app::ButtonModule::kDebounceTime - 1U);
		testpsal::runTimeouts(timeoutManager, button);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());

		testpsal::advanceTick(1U);
		testpsal::runTimeouts(timeoutManager, button);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::ButtonClicked>(
		    config::ModuleId::LedModule, [](messages::ButtonClicked const& msg) { return msg.buttonIndex == 0U; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(ModulesTest, ButtonBouncingRestartsDebounce) {
		TimeoutManager timeoutManager {};
		app::ButtonModule button {timeoutManager};

		testpsal::deliver<config::ModuleId::ButtonModule>(button, InputChanged {0U, true});
		testpsal::advanceTick(5U);
		testpsal::deliver<config::ModuleId::ButtonModule>(button, InputChanged {0U, false}); // bounce
		testpsal::advanceTick(5U);
		testpsal::deliver<config::ModuleId::ButtonModule>(button, InputChanged {0U, true});

		testpsal::advanceTick(app::ButtonModule::kDebounceTime - 1U);
		testpsal::runTimeouts(timeoutManager, button);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());

		testpsal::advanceTick(1U);
		testpsal::runTimeouts(timeoutManager, button);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::ButtonClicked>(
		    config::ModuleId::LedModule, [](messages::ButtonClicked const& msg) { return msg.buttonIndex == 0U; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(ModulesTest, ButtonReleaseSendsNothing) {
		TimeoutManager timeoutManager {};
		app::ButtonModule button {timeoutManager};

		testpsal::deliver<config::ModuleId::ButtonModule>(button, InputChanged {0U, true});
		testpsal::advanceTick(app::ButtonModule::kDebounceTime);
		testpsal::runTimeouts(timeoutManager, button);
		testpsal::deliver<config::ModuleId::ButtonModule>(button, InputChanged {0U, false});
		testpsal::advanceTick(app::ButtonModule::kDebounceTime);
		testpsal::runTimeouts(timeoutManager, button);

		// only the click on press
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::ButtonClicked>(
		    config::ModuleId::LedModule, [](messages::ButtonClicked const& msg) { return msg.buttonIndex == 0U; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST(ModulesDeathTest, ButtonRejectsUnexpectedMessage) {
		TimeoutManager timeoutManager {};
		app::ButtonModule button {timeoutManager};
		EXPECT_DEATH(testpsal::deliverUnsafe(button, SerialRx {65U}),
		             testsupport::assertPattern(
		                 config::ScopeId::KojinScope,
		                 static_cast<std::uint32_t>(kojin::KojinAssertId::UnexpectedMessage)));
	}

	// --- LedModule ---------------------------------------------------------------------------------------------

	TEST_F(ModulesTest, LedBlinksWithSlowIntervalAfterStart) {
		TimeoutManager timeoutManager {};
		app::LedModule led {timeoutManager};
		led.start();

		testpsal::advanceTick(app::LedModule::kSlowIntervalMs - 1U);
		testpsal::runTimeouts(timeoutManager, led);
		EXPECT_EQ(testpsal::state().ledToggles, 0U);

		testpsal::advanceTick(1U);
		testpsal::runTimeouts(timeoutManager, led);
		EXPECT_EQ(testpsal::state().ledToggles, 1U);

		testpsal::advanceTick(app::LedModule::kSlowIntervalMs);
		testpsal::runTimeouts(timeoutManager, led);
		EXPECT_EQ(testpsal::state().ledToggles, 2U);
	}

	TEST_F(ModulesTest, LedButtonClickTogglesIntervalAndReports) {
		TimeoutManager timeoutManager {};
		app::LedModule led {timeoutManager};
		led.start();

		testpsal::deliver<config::ModuleId::LedModule>(led, messages::ButtonClicked {0U});
		EXPECT_EQ(led.intervalMs(), app::LedModule::kFastIntervalMs);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::BlinkIntervalChanged>(
		    config::ModuleId::ConsoleModule, [](messages::BlinkIntervalChanged const& msg) {
			    return msg.intervalMs == app::LedModule::kFastIntervalMs;
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());

		testpsal::advanceTick(app::LedModule::kFastIntervalMs);
		testpsal::runTimeouts(timeoutManager, led);
		EXPECT_EQ(testpsal::state().ledToggles, 1U);

		testpsal::deliver<config::ModuleId::LedModule>(led, messages::ButtonClicked {0U});
		EXPECT_EQ(led.intervalMs(), app::LedModule::kSlowIntervalMs);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::BlinkIntervalChanged>(
		    config::ModuleId::ConsoleModule, [](messages::BlinkIntervalChanged const& msg) {
			    return msg.intervalMs == app::LedModule::kSlowIntervalMs;
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(ModulesTest, LedSetIntervalClampsMinimum) {
		TimeoutManager timeoutManager {};
		app::LedModule led {timeoutManager};

		testpsal::deliver<config::ModuleId::LedModule>(led, messages::SetBlinkInterval {1U});
		EXPECT_EQ(led.intervalMs(), app::LedModule::kMinIntervalMs);
	}

	// --- ConsoleModule -----------------------------------------------------------------------------------------

	TEST_F(ModulesTest, ConsoleStartPrintsBannerAndHelp) {
		app::ConsoleModule console {};
		console.start();
		EXPECT_NE(testpsal::state().serialOutput.find("example1"), std::string::npos);
		EXPECT_NE(testpsal::state().serialOutput.find("f: fast"), std::string::npos);
	}

	TEST_F(ModulesTest, ConsoleCommandsRequestInterval) {
		app::ConsoleModule console {};
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, SerialRx {static_cast<std::uint8_t>('f')});
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, SerialRx {static_cast<std::uint8_t>('s')});

		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetBlinkInterval>(
		    config::ModuleId::LedModule, [](messages::SetBlinkInterval const& msg) {
			    return msg.intervalMs == app::LedModule::kFastIntervalMs;
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetBlinkInterval>(
		    config::ModuleId::LedModule, [](messages::SetBlinkInterval const& msg) {
			    return msg.intervalMs == app::LedModule::kSlowIntervalMs;
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(ModulesTest, ConsoleIgnoresUnknownCharacters) {
		app::ConsoleModule console {};
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, SerialRx {static_cast<std::uint8_t>('x')});
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, SerialRx {static_cast<std::uint8_t>('\r')});
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_TRUE(testpsal::state().serialOutput.empty());
	}

	TEST_F(ModulesTest, ConsoleHelpCommandPrintsHelp) {
		app::ConsoleModule console {};
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, SerialRx {static_cast<std::uint8_t>('?')});
		EXPECT_NE(testpsal::state().serialOutput.find("f: fast"), std::string::npos);
	}

	TEST_F(ModulesTest, ConsoleGoodCommandSendsHighPrioTextWhileLocked) {
		app::ConsoleModule console {};
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, SerialRx {static_cast<std::uint8_t>('g')});

		EXPECT_EQ(testpsal::state().serialOutput, "g: low-prio line, first half ... second half\r\n");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::PrintHighPrioText>(
		    config::ModuleId::HighPrioTextModule, [](messages::PrintHighPrioText const&) { return true; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_EQ(testpsal::state().msgsSentWhileHighPrioLocked, 1U);
		EXPECT_FALSE(testpsal::state().highPrioLocked); // released at the end of the command
	}

	TEST_F(ModulesTest, ConsoleBadCommandSendsHighPrioTextWithoutLock) {
		app::ConsoleModule console {};
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, SerialRx {static_cast<std::uint8_t>('b')});

		EXPECT_EQ(testpsal::state().serialOutput, "b: low-prio line, first half ... second half\r\n");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::PrintHighPrioText>(
		    config::ModuleId::HighPrioTextModule, [](messages::PrintHighPrioText const&) { return true; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_EQ(testpsal::state().msgsSentWhileHighPrioLocked, 0U);
	}

	// --- HighPrioTextModule ------------------------------------------------------------------------------------

	TEST_F(ModulesTest, HighPrioTextModulePrintsText) {
		app::HighPrioTextModule module {};
		testpsal::deliver<config::ModuleId::HighPrioTextModule>(module, messages::PrintHighPrioText {});
		EXPECT_EQ(testpsal::state().serialOutput, app::HighPrioTextModule::kText);
	}

	TEST_F(ModulesTest, ConsolePrintsIntervalChange) {
		app::ConsoleModule console {};
		testpsal::deliver<config::ModuleId::ConsoleModule>(console, messages::BlinkIntervalChanged {250U});
		EXPECT_EQ(testpsal::state().serialOutput, "LED interval: 250 ms\r\n");
	}
} // namespace
