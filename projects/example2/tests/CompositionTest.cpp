// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of the context compositions (ApplicationHighPrio, ApplicationLowPrio) and of the Application: only the routing
// (ModuleId -> module, ModuleId range -> context) and the priority of signals. The module behaviour is tested in
// the module tests; what a module received is observed through its effects on the test PSAL.

#include <cstddef>
#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/timer/Tick.h"

#include "app/AppAsserts.h"
#include "app/app/Application.h"
#include "app/app/ApplicationHighPrio.h"
#include "app/app/ApplicationLowPrio.h"
#include "app/kojin/KojinAsserts.h"
#include "app/messages/AppMsgs.h"

#include "support/AssertPattern.h"
#include "support/TestPsal.h"

namespace {
	std::string appAssertPattern(app::AppAssertId const assertId) {
		return testsupport::assertPattern(config::ScopeId::AppScope, static_cast<std::uint32_t>(assertId));
	}

	std::string kojinAssertPattern(kojin::KojinAssertId const assertId) {
		return testsupport::assertPattern(config::ScopeId::KojinScope, static_cast<std::uint32_t>(assertId));
	}

	/// For ApplicationLowPrio without an Application; the routing tests never query it.
	class UnusedBufferUsageSource final : public app::BufferUsageSource {
	public:
		void takeBufferUsages(app::BufferUsages& usages) noexcept final {
			usages = app::BufferUsages {};
		}
	};

	class CompositionTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}
	};

	/// Starts the high-priority modules: both timers expire right away and both modules request the bus.
	/// Stts22hModule (started first) gets it, Lps22dfModule waits. Signals are only recorded by the test PSAL.
	void start(app::ApplicationHighPrio& modules) {
		modules.start();
		modules.work(gnd::timer::getTick());
		testpsal::state().sentMsgs = testsupport::MsgSpy {};
		ASSERT_TRUE(testpsal::verifyNextSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Ready));
		ASSERT_TRUE(testpsal::state().sentSignals.empty());
	}

	// --- ApplicationHighPrio ---------------------------------------------------------------------------------------

	TEST_F(CompositionTest, HighPrioRoutesSignalToStts22hModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		start(modules);

		modules.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Ready);
		modules.work(gnd::timer::getTick());
		ASSERT_EQ(testpsal::state().transfers.size(), 1U);
		EXPECT_EQ(testpsal::state().transfers[0U].moduleId, config::ModuleId::Stts22hModule);
	}

	TEST_F(CompositionTest, BusPassesFromStts22hModuleToLps22dfModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		start(modules);
		modules.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Ready);
		modules.work(gnd::timer::getTick()); // WHOAMI

		// No answer: Stts22hModule releases the bus, which passes it on to the waiting Lps22dfModule.
		testpsal::completeTransfer(psal::I2c1::Result::Nack);
		modules.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Done);
		modules.work(gnd::timer::getTick());
		ASSERT_TRUE(testpsal::verifyNextSignal(config::ModuleId::Lps22dfModule, config::SignalId::I2c1Ready));

		modules.pushSignal(config::ModuleId::Lps22dfModule, config::SignalId::I2c1Ready);
		modules.work(gnd::timer::getTick());
		ASSERT_EQ(testpsal::state().transfers.size(), 2U);
		EXPECT_EQ(testpsal::state().transfers[1U].moduleId, config::ModuleId::Lps22dfModule);
	}

	TEST_F(CompositionTest, HighPrioProcessesSignalsBeforeMessages) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		start(modules);

		// The message is sent first, but the signal is processed first: the module is still switched on and
		// starts the transfer. In the opposite order it would release the bus without a transfer.
		messages::SetMeasurementEnabled const msg {false};
		modules.push(gnd::makeRawMsg<config::ModuleId::Stts22hModule>(msg));
		modules.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Ready);
		modules.work(gnd::timer::getTick());

		EXPECT_EQ(testpsal::state().transfers.size(), 1U);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& sent) { return !sent.enabled; }));
	}

	TEST_F(CompositionTest, HighPrioRoutesMsgAndTimeoutToStts22hModule) {
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		messages::SetMeasurementInterval const msg {100U};
		modules.push(gnd::makeRawMsg<config::ModuleId::Stts22hModule>(msg));
		modules.work(gnd::timer::getTick());
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule,
		    [](messages::MeasurementChanged const& sent) { return sent.intervalMs == 100U; }));

		messages::SetMeasurementInterval const lps22dfMsg {200U};
		modules.push(gnd::makeRawMsg<config::ModuleId::Lps22dfModule>(lps22dfMsg));
		modules.work(gnd::timer::getTick());
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& sent) {
			    return (sent.sensor == messages::Sensor::Lps22df) && (sent.intervalMs == 200U);
		    }));

		start(modules); // timeouts -> requests
	}

	TEST(CompositionDeathTest, HighPrioRejectsUnknownSignalReceiver) {
		testpsal::reset();
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		modules.pushSignal(config::ModuleId::ConsoleModule, config::SignalId::I2c1Done); // low-priority module
		EXPECT_DEATH(modules.work(gnd::timer::getTick()),
		             kojinAssertPattern(kojin::KojinAssertId::UnknownReceiver));
	}

	TEST(CompositionDeathTest, HighPrioAssertsOnFullSignalBuffer) {
		testpsal::reset();
		gnd::buffer::IdleManager idleManager {};
		app::ApplicationHighPrio modules {idleManager};
		EXPECT_DEATH(
		    {
			    for (std::uint32_t i {0U}; i < 100U; ++i) {
				    modules.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Done);
			    }
		    },
		    appAssertPattern(app::AppAssertId::BufferFull));
	}

	// --- ApplicationLowPrio ----------------------------------------------------------------------------------------

	TEST_F(CompositionTest, LowPrioRoutesMsgToConsoleModule) {
		gnd::buffer::IdleManager idleManager {};
		UnusedBufferUsageSource bufferUsageSource {};
		app::ApplicationLowPrio modules {idleManager, bufferUsageSource};
		messages::TemperatureMeasured const msg {2345};
		modules.push(gnd::makeRawMsg<config::ModuleId::ConsoleModule>(msg));
		modules.work();
		EXPECT_EQ(testpsal::state().serialOutput, "t: T = 23.45 C\r\n");
	}

	TEST(CompositionDeathTest, LowPrioRejectsUnknownReceiver) {
		testpsal::reset();
		gnd::buffer::IdleManager idleManager {};
		UnusedBufferUsageSource bufferUsageSource {};
		app::ApplicationLowPrio modules {idleManager, bufferUsageSource};
		messages::SetMeasurementEnabled const msg {true};
		modules.push(gnd::makeRawMsg<config::ModuleId::Stts22hModule>(msg)); // high-priority module
		EXPECT_DEATH(modules.work(), kojinAssertPattern(kojin::KojinAssertId::UnknownReceiver));
	}

	// --- Application -------------------------------------------------------------------------------------------

	TEST_F(CompositionTest, ApplicationRoutesByModuleIdRange) {
		app::Application application {};
		messages::TemperatureMeasured const lowPrioMsg {100};
		application.push(gnd::makeRawMsg<config::ModuleId::ConsoleModule>(lowPrioMsg));
		EXPECT_TRUE(application.isHighPrioIdle());
		EXPECT_FALSE(application.isLowPrioIdle());
		application.work();
		EXPECT_EQ(testpsal::state().serialOutput, "t: T = 1.00 C\r\n");

		messages::SetMeasurementEnabled const highPrioMsg {true};
		application.push(gnd::makeRawMsg<config::ModuleId::Stts22hModule>(highPrioMsg));
		EXPECT_FALSE(application.isHighPrioIdle());
		application.workHighPrio();
		application.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Done);
		EXPECT_FALSE(application.isHighPrioIdle());
	}

	TEST_F(CompositionTest, ApplicationReportsIdlePerContext) {
		app::Application application {};
		EXPECT_TRUE(application.isHighPrioIdle());
		EXPECT_TRUE(application.isLowPrioIdle());

		application.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Done); // signals count too
		EXPECT_FALSE(application.isHighPrioIdle());
		EXPECT_TRUE(application.isLowPrioIdle());

		messages::TemperatureMeasured const lowPrioMsg {100};
		application.push(gnd::makeRawMsg<config::ModuleId::ConsoleModule>(lowPrioMsg));
		application.workHighPrio(); // the signal is ignored (no sequence running)
		EXPECT_TRUE(application.isHighPrioIdle());
		EXPECT_FALSE(application.isLowPrioIdle());

		application.work();
		EXPECT_TRUE(application.isLowPrioIdle());
	}

	TEST_F(CompositionTest, ApplicationTakesBufferPeaksOfBothContexts) {
		app::Application application {};
		messages::TemperatureMeasured const lowPrioMsg {100};
		application.push(gnd::makeRawMsg<config::ModuleId::ConsoleModule>(lowPrioMsg));
		application.pushSignal(config::ModuleId::Stts22hModule, config::SignalId::I2c1Done);

		app::BufferUsages usages {};
		application.takeBufferUsages(usages);
		EXPECT_EQ(usages.highPrioMessages.peak, 0U);
		EXPECT_EQ(usages.highPrioMessages.capacity, 256U);
		EXPECT_EQ(usages.highPrioSignals.peak, 1U);
		EXPECT_EQ(usages.highPrioSignals.capacity, 8U);
		EXPECT_GT(usages.lowPrioMessages.peak, 0U);
		EXPECT_EQ(usages.lowPrioMessages.capacity, 512U);

		std::size_t const lowPrioPeak {usages.lowPrioMessages.peak};
		application.workHighPrio();
		application.work();
		application.takeBufferUsages(usages); // the new measurement started with the elements still buffered
		EXPECT_EQ(usages.highPrioSignals.peak, 1U);
		EXPECT_EQ(usages.lowPrioMessages.peak, lowPrioPeak);

		application.takeBufferUsages(usages); // empty since the last query
		EXPECT_EQ(usages.highPrioSignals.peak, 0U);
		EXPECT_EQ(usages.lowPrioMessages.peak, 0U);
	}

	TEST(CompositionDeathTest, ApplicationRejectsSignalForLowPrioModule) {
		testpsal::reset();
		app::Application application {};
		EXPECT_DEATH(application.pushSignal(config::ModuleId::ConsoleModule, config::SignalId::I2c1Done),
		             appAssertPattern(app::AppAssertId::UnknownReceiver));
	}

	TEST(CompositionDeathTest, ApplicationRejectsReceiverOutsideRanges) {
		testpsal::reset();
		app::Application application {};
		messages::TemperatureMeasured const msg {0};
		gnd::RawMsg const rawMsg {config::ModuleId::None,
		                                 gnd::TypeIdOf<messages::TemperatureMeasured>::kValue,
		                                 static_cast<std::uint16_t>(sizeof(msg)), &msg};
		EXPECT_DEATH(application.push(rawMsg), appAssertPattern(app::AppAssertId::UnknownReceiver));
	}
} // namespace
