// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of Stts22hModule with the real app::I2c1Bus on top of the mocked psal::I2c1 (support/TestPsal). The test
// completes the transfers and delivers the signals itself, so every step of a sequence can be checked.
//
// Reservation is observed at the bus: a request on a free bus sends I2c1Ready right away (recorded in
// testpsal::state().sentSignals), a release shows as !m_bus.isOwner().

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "gnd/timer/TimeoutManager.h"
#include "minerva/DriverMsgs.h"

#include "app/AppAsserts.h"
#include "app/bus/I2c1Bus.h"
#include "app/kojin/KojinAsserts.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/Stts22hModule.h"

#include "support/AssertPattern.h"
#include "support/TestPsal.h"

namespace {
	using app::I2c1Bus;
	using app::Stts22hModule;
	using gnd::timer::TimeoutManager;

	constexpr config::ModuleId kModuleId {config::ModuleId::Stts22hModule};
	constexpr config::ModuleId kOtherUser {config::ModuleId::Lps22dfModule}; // occupies the bus in some tests
	constexpr std::uint8_t kAddress {0x38U};

	/// The bus has granted itself to the module (I2c1Ready sent): deliver the signal.
	void ready(Stts22hModule& module) {
		ASSERT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
		testpsal::deliverSignal(module, kModuleId, config::SignalId::I2c1Ready);
	}

	void done(Stts22hModule& module, I2c1Bus::Result const result, std::vector<std::uint8_t> const& rx = {}) {
		testpsal::completeTransfer(result, rx);
		testpsal::deliverSignal(module, kModuleId, config::SignalId::I2c1Done);
	}

	::testing::AssertionResult isTransfer(std::size_t const index, std::vector<std::uint8_t> const& tx,
	                                      std::size_t const rxLength) {
		auto const& transfers {testpsal::state().transfers};
		if (index >= transfers.size()) {
			return ::testing::AssertionFailure() << "only " << transfers.size() << " transfer(s)";
		}
		testpsal::I2cTransfer const& transfer {transfers[index]};
		if ((transfer.moduleId != kModuleId) || (transfer.address != kAddress) || (transfer.tx != tx) ||
		    (transfer.rxLength != rxLength)) {
			return ::testing::AssertionFailure() << "transfer " << index << " differs";
		}
		return ::testing::AssertionSuccess();
	}

	::testing::AssertionResult reportsSettings(bool const enabled, std::uint16_t const intervalMs) {
		return testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [enabled, intervalMs](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Stts22h) && (msg.enabled == enabled) &&
			           (msg.intervalMs == intervalMs);
		    });
	}

	::testing::AssertionResult reportsTemperature(std::int16_t const centiCelsius) {
		return testpsal::state().sentMsgs.verifyNext<messages::TemperatureMeasured>(
		    config::ModuleId::ConsoleModule,
		    [centiCelsius](messages::TemperatureMeasured const& msg) { return msg.centiCelsius == centiCelsius; });
	}

	::testing::AssertionResult reportsFailure(messages::SensorFault const fault) {
		return testpsal::state().sentMsgs.verifyNext<messages::SensorFailed>(
		    config::ModuleId::ConsoleModule, [fault](messages::SensorFailed const& msg) {
			    return (msg.sensor == messages::Sensor::Stts22h) && (msg.fault == fault);
		    });
	}

	class Stts22hModuleTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}

		/// start() and the first full sequence: configuration and first measurement (23.45 degree Celsius).
		void startAndConfigure() {
			m_module.start();
			testpsal::runTimeouts(m_timeoutManager, m_module);
			ready(m_module);
			done(m_module, I2c1Bus::Result::Ok, {0xA0U});
			done(m_module, I2c1Bus::Result::Ok);
			done(m_module, I2c1Bus::Result::Ok, {0x29U, 0x09U});
			testpsal::state().transfers.clear();
			testpsal::state().sentMsgs = testsupport::MsgSpy {};
		}

		void nextInterval() {
			testpsal::advanceTick(m_module.intervalMs());
			testpsal::runTimeouts(m_timeoutManager, m_module);
		}

		/// Another module reserves the bus (its I2c1Ready is consumed here).
		void occupyBus() {
			m_bus.request(kOtherUser);
			ASSERT_TRUE(testpsal::verifyNextSignal(kOtherUser, config::SignalId::I2c1Ready));
		}

		TimeoutManager m_timeoutManager {};
		I2c1Bus m_bus {};
		Stts22hModule m_module {m_timeoutManager, m_bus};
	};

	TEST_F(Stts22hModuleTest, StartReportsSettingsAndRequestsBusRightAway) {
		m_module.start();
		EXPECT_TRUE(reportsSettings(true, Stts22hModule::kDefaultIntervalMs));
		EXPECT_TRUE(testpsal::state().sentSignals.empty());

		testpsal::runTimeouts(m_timeoutManager, m_module);
		EXPECT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
		EXPECT_TRUE(m_bus.isOwner(kModuleId));
		EXPECT_TRUE(testpsal::state().transfers.empty()); // nothing before I2c1Ready is delivered
	}

	TEST_F(Stts22hModuleTest, FirstSequenceConfiguresAndMeasuresInOneReservation) {
		m_module.start();
		testpsal::runTimeouts(m_timeoutManager, m_module);
		static_cast<void>(reportsSettings(true, Stts22hModule::kDefaultIntervalMs));

		ready(m_module);
		EXPECT_TRUE(isTransfer(0U, {0x01U}, 1U)); // WHOAMI

		done(m_module, I2c1Bus::Result::Ok, {0xA0U});
		EXPECT_TRUE(isTransfer(1U, {0x04U, 0b0'1'00'1'1'0'0U}, 0U)); // CTRL

		done(m_module, I2c1Bus::Result::Ok);
		EXPECT_TRUE(isTransfer(2U, {0x06U}, 2U)); // TEMP_L_OUT, TEMP_H_OUT
		EXPECT_TRUE(m_module.isConfigured());
		EXPECT_TRUE(m_bus.isOwner(kModuleId));

		done(m_module, I2c1Bus::Result::Ok, {0x29U, 0x09U}); // 0x0929 = 2345
		EXPECT_TRUE(reportsTemperature(2345));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_FALSE(m_bus.isOwner(kModuleId)); // released
		EXPECT_TRUE(testpsal::state().sentSignals.empty());
	}

	TEST_F(Stts22hModuleTest, ConfiguredSensorIsOnlyMeasured) {
		startAndConfigure();

		nextInterval();
		ready(m_module);
		EXPECT_TRUE(isTransfer(0U, {0x06U}, 2U));

		done(m_module, I2c1Bus::Result::Ok, {0xF6U, 0xFFU}); // -10 = -0.10 degree Celsius
		EXPECT_TRUE(reportsTemperature(-10));
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
		EXPECT_EQ(testpsal::state().transfers.size(), 1U);
	}

	TEST_F(Stts22hModuleTest, WrongIdReportsFailureAndConfiguresAgain) {
		m_module.start();
		testpsal::runTimeouts(m_timeoutManager, m_module);
		static_cast<void>(reportsSettings(true, Stts22hModule::kDefaultIntervalMs));
		ready(m_module);
		done(m_module, I2c1Bus::Result::Ok, {0x42U});

		EXPECT_TRUE(reportsFailure(messages::SensorFault::WrongId));
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
		EXPECT_FALSE(m_module.isConfigured());

		nextInterval();
		ready(m_module);
		EXPECT_TRUE(isTransfer(1U, {0x01U}, 1U)); // WHOAMI again
	}

	TEST_F(Stts22hModuleTest, NackDuringMeasurementReportsFailureAndConfiguresAgain) {
		startAndConfigure();

		nextInterval();
		ready(m_module);
		done(m_module, I2c1Bus::Result::Nack);
		EXPECT_TRUE(reportsFailure(messages::SensorFault::Nack));
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
		EXPECT_FALSE(m_module.isConfigured());

		nextInterval();
		ready(m_module);
		EXPECT_TRUE(isTransfer(1U, {0x01U}, 1U));
	}

	TEST_F(Stts22hModuleTest, BusErrorReportsFailure) {
		startAndConfigure();
		nextInterval();
		ready(m_module);
		done(m_module, I2c1Bus::Result::Error);
		EXPECT_TRUE(reportsFailure(messages::SensorFault::BusError));
	}

	TEST_F(Stts22hModuleTest, SignalsThatDoNotFitTheStateAreIgnored) {
		startAndConfigure();

		testpsal::deliverSignal(m_module, kModuleId, config::SignalId::I2c1Done); // idle
		testpsal::deliverSignal(m_module, kModuleId, config::SignalId::I2c1Ready);
		EXPECT_TRUE(testpsal::state().transfers.empty());

		occupyBus();
		nextInterval(); // waits for the bus
		testpsal::deliverSignal(m_module, kModuleId, config::SignalId::I2c1Ready); // not the owner yet
		EXPECT_TRUE(testpsal::state().transfers.empty());

		m_bus.release(kOtherUser); // passes the bus on
		ready(m_module);
		testpsal::deliverSignal(m_module, kModuleId, config::SignalId::I2c1Done); // transfer still running
		EXPECT_EQ(testpsal::state().transfers.size(), 1U);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());

		done(m_module, I2c1Bus::Result::Ok, {0x00U, 0x00U});
		EXPECT_TRUE(reportsTemperature(0));
	}

	TEST_F(Stts22hModuleTest, SwitchedOffWhileWaitingReleasesBusOnReady) {
		startAndConfigure();
		occupyBus();
		nextInterval(); // waits for the bus
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {false});
		EXPECT_TRUE(reportsSettings(false, Stts22hModule::kDefaultIntervalMs));

		m_bus.release(kOtherUser);
		ready(m_module);
		EXPECT_TRUE(testpsal::state().transfers.empty());
		EXPECT_FALSE(m_bus.isOwner(kModuleId));

		testpsal::advanceTick(10U * Stts22hModule::kMaxIntervalMs);
		testpsal::runTimeouts(m_timeoutManager, m_module);
		EXPECT_TRUE(testpsal::state().sentSignals.empty()); // timer stopped: no new request
	}

	TEST_F(Stts22hModuleTest, SwitchedOffDuringTransferReleasesBusWithoutResult) {
		startAndConfigure();
		nextInterval();
		ready(m_module);
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {false});
		static_cast<void>(reportsSettings(false, Stts22hModule::kDefaultIntervalMs));

		done(m_module, I2c1Bus::Result::Ok, {0x29U, 0x09U});
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
	}

	TEST_F(Stts22hModuleTest, SwitchingOnConfiguresAgain) {
		startAndConfigure();
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {false});
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {true});
		EXPECT_FALSE(m_module.isConfigured());

		testpsal::runTimeouts(m_timeoutManager, m_module); // measures right away
		ready(m_module);
		EXPECT_TRUE(isTransfer(0U, {0x01U}, 1U));
	}

	TEST_F(Stts22hModuleTest, IntervalIsLimitedAndUsed) {
		startAndConfigure();
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementInterval {10U});
		EXPECT_TRUE(reportsSettings(true, Stts22hModule::kMinIntervalMs));
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementInterval {5000U});
		EXPECT_TRUE(reportsSettings(true, Stts22hModule::kMaxIntervalMs));
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementInterval {250U});
		EXPECT_TRUE(reportsSettings(true, 250U));

		testpsal::advanceTick(249U);
		testpsal::runTimeouts(m_timeoutManager, m_module);
		EXPECT_TRUE(testpsal::state().sentSignals.empty());
		testpsal::advanceTick(1U);
		testpsal::runTimeouts(m_timeoutManager, m_module);
		EXPECT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
	}

	TEST_F(Stts22hModuleTest, MeasurementIsSkippedWhileSequenceIsRunning) {
		startAndConfigure();
		occupyBus();
		nextInterval(); // waits for the bus
		nextInterval();
		nextInterval();

		m_bus.release(kOtherUser);
		ready(m_module); // granted once
		done(m_module, I2c1Bus::Result::Ok, {0x29U, 0x09U});
		EXPECT_TRUE(reportsTemperature(2345));
		EXPECT_TRUE(testpsal::state().sentSignals.empty());

		nextInterval();
		EXPECT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
	}

	TEST(Stts22hModuleDeathTest, UnexpectedMessageAsserts) {
		testpsal::reset();
		TimeoutManager timeoutManager {};
		I2c1Bus bus {};
		Stts22hModule module {timeoutManager, bus};
		EXPECT_DEATH(testpsal::deliverUnsafe(module, minerva::SerialRx {65U}), // default branch, generated
		             testsupport::assertPattern(
		                 config::ScopeId::KojinScope,
		                 static_cast<std::uint32_t>(kojin::KojinAssertId::UnexpectedMessage)));
	}

	TEST(Stts22hModuleDeathTest, UnexpectedSignalAsserts) {
		testpsal::reset();
		TimeoutManager timeoutManager {};
		I2c1Bus bus {};
		Stts22hModule module {timeoutManager, bus};
		EXPECT_DEATH(testpsal::deliverSignal(module, kModuleId, config::SignalId::None),
		             testsupport::assertPattern(config::ScopeId::AppScope,
		                                        static_cast<std::uint32_t>(app::AppAssertId::UnexpectedSignal)));
	}
} // namespace
