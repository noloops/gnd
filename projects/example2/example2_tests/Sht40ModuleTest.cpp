// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of Sht40Module with the real app::I2c1Bus on top of the mocked psal::I2c1 (support/TestPsal). What is new
// compared to the register sensors: two reservations per command with a wait in between, the CRC check and the
// serial number as identification. The parts shared with Stts22hModule (switching, interval, ignored signals) are
// tested in detail in Stts22hModuleTest.
//
// CRC and conversion test vectors: datasheet example 0xBEEF -> 0x92, values computed independently.

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/Sht40Module.h"

#include "support/TestPsal.h"

namespace {
	using app::I2c1Bus;
	using app::Sht40Module;
	using gnd::timer::TimeoutManager;

	constexpr config::ModuleId kModuleId {config::ModuleId::Sht40Module};
	constexpr config::ModuleId kOtherUser {config::ModuleId::Lps22dfModule};
	constexpr std::uint8_t kAddress {0x44U};

	// Answers: value MSB, LSB, CRC, value MSB, LSB, CRC.
	std::vector<std::uint8_t> const kSerialNumber {0x12U, 0x34U, 0x37U, 0x56U, 0x78U, 0x7DU};
	std::vector<std::uint8_t> const kMeasurement {0x66U, 0x67U, 0xA2U, 0x80U, 0x00U, 0xA2U}; // 25.00 C, 56.50 %

	void ready(Sht40Module& module) {
		ASSERT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
		testpsal::deliverSignal(module, kModuleId, config::SignalId::I2c1Ready);
	}

	void done(Sht40Module& module, I2c1Bus::Result const result, std::vector<std::uint8_t> const& rx = {}) {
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

	::testing::AssertionResult reportsHumidity(std::int16_t const centiCelsius, std::uint16_t const centiPercent) {
		return testpsal::state().sentMsgs.verifyNext<messages::HumidityMeasured>(
		    config::ModuleId::ConsoleModule, [centiCelsius, centiPercent](messages::HumidityMeasured const& msg) {
			    return (msg.centiCelsius == centiCelsius) && (msg.centiPercent == centiPercent);
		    });
	}

	class Sht40ModuleTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}

		/// The wait between command and answer, then the module requests the bus again.
		void waitForAnswer() {
			testpsal::advanceTick(Sht40Module::kCommandTimeMs);
			testpsal::runTimeouts(m_timeoutManager, m_module);
		}

		/// start() and the first full sequence: serial number, then the first measurement.
		void startAndConfigure() {
			m_module.start();
			testpsal::runTimeouts(m_timeoutManager, m_module);
			ready(m_module);
			done(m_module, I2c1Bus::Result::Ok);
			waitForAnswer();
			ready(m_module);
			done(m_module, I2c1Bus::Result::Ok, kSerialNumber);
			done(m_module, I2c1Bus::Result::Ok);
			waitForAnswer();
			ready(m_module);
			done(m_module, I2c1Bus::Result::Ok, kMeasurement);
			testpsal::state().transfers.clear();
			testpsal::state().sentMsgs = testsupport::MsgSpy {};
		}

		/// Next measurement up to the written command (bus released, waiting for the answer): the time runs tick by
		/// tick until the measure timer has requested the bus.
		void nextMeasurementCommand() {
			for (std::uint32_t tick {0U}; (tick <= m_module.intervalMs()) && testpsal::state().sentSignals.empty();
			     ++tick) {
				testpsal::advanceTick(1U);
				testpsal::runTimeouts(m_timeoutManager, m_module);
			}
			ready(m_module);
			done(m_module, I2c1Bus::Result::Ok);
		}

		TimeoutManager m_timeoutManager {};
		I2c1Bus m_bus {};
		Sht40Module m_module {m_timeoutManager, m_bus};
	};

	TEST_F(Sht40ModuleTest, FirstMeasurementReadsSerialNumberThenMeasuresWithTwoReservationsEach) {
		m_module.start();
		testpsal::runTimeouts(m_timeoutManager, m_module);
		ready(m_module);
		EXPECT_TRUE(isTransfer(0U, {0x89U}, 0U)); // read serial number

		done(m_module, I2c1Bus::Result::Ok);
		EXPECT_FALSE(m_bus.isOwner(kModuleId)); // released during the wait

		testpsal::advanceTick(Sht40Module::kCommandTimeMs - 1U);
		testpsal::runTimeouts(m_timeoutManager, m_module);
		EXPECT_TRUE(testpsal::state().sentSignals.empty());
		testpsal::advanceTick(1U);
		testpsal::runTimeouts(m_timeoutManager, m_module);
		ready(m_module);
		EXPECT_TRUE(isTransfer(1U, {}, 6U)); // read the answer

		done(m_module, I2c1Bus::Result::Ok, kSerialNumber);
		EXPECT_TRUE(m_module.isConfigured());
		EXPECT_TRUE(isTransfer(2U, {0xFDU}, 0U)); // measurement command in the same reservation

		done(m_module, I2c1Bus::Result::Ok);
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
		waitForAnswer();
		ready(m_module);
		EXPECT_TRUE(isTransfer(3U, {}, 6U));

		done(m_module, I2c1Bus::Result::Ok, kMeasurement);
		static_cast<void>(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Sht40) && msg.enabled;
		    }));
		EXPECT_TRUE(reportsHumidity(2500, 5650));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
	}

	TEST_F(Sht40ModuleTest, ConfiguredSensorIsOnlyMeasured) {
		startAndConfigure();
		nextMeasurementCommand();
		EXPECT_TRUE(isTransfer(0U, {0xFDU}, 0U));
		waitForAnswer();
		ready(m_module);
		done(m_module, I2c1Bus::Result::Ok, {0x00U, 0x00U, 0x81U, 0xFFU, 0xFFU, 0xACU});
		EXPECT_TRUE(reportsHumidity(-4500, 10000)); // limits: -45 C; RH limited to 100 %
		EXPECT_EQ(testpsal::state().transfers.size(), 2U);
	}

	TEST_F(Sht40ModuleTest, HumidityBelowZeroIsLimited) {
		startAndConfigure();
		nextMeasurementCommand();
		waitForAnswer();
		ready(m_module);
		done(m_module, I2c1Bus::Result::Ok, {0xFFU, 0xFFU, 0xACU, 0x00U, 0x00U, 0x81U});
		EXPECT_TRUE(reportsHumidity(13000, 0)); // 130 C (upper limit of the formula); RH -6 % limited to 0
	}

	TEST_F(Sht40ModuleTest, CrcErrorReportsFailureAndIdentifiesAgain) {
		startAndConfigure();
		nextMeasurementCommand();
		waitForAnswer();
		ready(m_module);
		done(m_module, I2c1Bus::Result::Ok, {0x66U, 0x67U, 0xA2U, 0x80U, 0x00U, 0x00U}); // second CRC wrong

		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SensorFailed>(
		    config::ModuleId::ConsoleModule, [](messages::SensorFailed const& msg) {
			    return (msg.sensor == messages::Sensor::Sht40) && (msg.fault == messages::SensorFault::Crc);
		    }));
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
		EXPECT_FALSE(m_module.isConfigured());

		nextMeasurementCommand();
		EXPECT_TRUE(isTransfer(2U, {0x89U}, 0U)); // serial number again
	}

	TEST_F(Sht40ModuleTest, NackOnReadReportsFailure) {
		startAndConfigure();
		nextMeasurementCommand();
		waitForAnswer();
		ready(m_module);
		done(m_module, I2c1Bus::Result::Nack);
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SensorFailed>(
		    config::ModuleId::ConsoleModule, [](messages::SensorFailed const& msg) {
			    return (msg.sensor == messages::Sensor::Sht40) && (msg.fault == messages::SensorFault::Nack);
		    }));
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
	}

	TEST_F(Sht40ModuleTest, OtherModulesUseTheBusDuringTheWait) {
		startAndConfigure();
		nextMeasurementCommand();

		m_bus.request(kOtherUser); // the bus is free during the wait
		EXPECT_TRUE(testpsal::verifyNextSignal(kOtherUser, config::SignalId::I2c1Ready));

		waitForAnswer(); // Sht40Module requests and waits for the other module
		EXPECT_TRUE(testpsal::state().sentSignals.empty());
		m_bus.release(kOtherUser);
		ready(m_module);
		done(m_module, I2c1Bus::Result::Ok, kMeasurement);
		EXPECT_TRUE(reportsHumidity(2500, 5650));
	}

	// Covers the generated handleRawMsg() of this module; the behaviour is tested in Stts22hModuleTest.
	TEST_F(Sht40ModuleTest, SettingsMessagesReachTheModule) {
		m_module.start();
		testpsal::state().sentMsgs = testsupport::MsgSpy {};
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementInterval {250U});
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {false});
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Sht40) && msg.enabled && (msg.intervalMs == 250U);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Sht40) && !msg.enabled && (msg.intervalMs == 250U);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(Sht40ModuleTest, SwitchedOffDuringTheWaitEndsWithoutBus) {
		startAndConfigure();
		nextMeasurementCommand();
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {false});

		testpsal::advanceTick(10U * Sht40Module::kMaxIntervalMs);
		testpsal::runTimeouts(m_timeoutManager, m_module);
		EXPECT_TRUE(testpsal::state().sentSignals.empty()); // neither the answer nor a new measurement
		EXPECT_FALSE(m_bus.isOwner(kModuleId));

		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {true});
		testpsal::runTimeouts(m_timeoutManager, m_module);
		ready(m_module);
		EXPECT_TRUE(isTransfer(1U, {0x89U}, 0U)); // switching on identifies again
	}
} // namespace
