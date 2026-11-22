// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of Lsm6dsv16xModule with the real app::I2c1Bus on top of the mocked psal::I2c1 (support/TestPsal). The
// sequence is handled by SensorModule (SensorModuleTest) and is the same as in Stts22hModule; here only what
// differs: the bytes on the bus, the conversion and the reports with Sensor::Lsm6dsv16x.

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/Lsm6dsv16xModule.h"

#include "support/TestPsal.h"

namespace {
	using app::I2c1Bus;
	using app::Lsm6dsv16xModule;
	using gnd::timer::TimeoutManager;

	constexpr config::ModuleId kModuleId {config::ModuleId::Lsm6dsv16xModule};
	constexpr std::uint8_t kAddress {0x6BU};

	void ready(Lsm6dsv16xModule& module) {
		ASSERT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
		testpsal::deliverSignal(module, kModuleId, config::SignalId::I2c1Ready);
	}

	void done(Lsm6dsv16xModule& module, I2c1Bus::Result const result, std::vector<std::uint8_t> const& rx = {}) {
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

	class Lsm6dsv16xModuleTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}

		TimeoutManager m_timeoutManager {};
		I2c1Bus m_bus {};
		Lsm6dsv16xModule m_module {m_timeoutManager, m_bus};
	};

	TEST_F(Lsm6dsv16xModuleTest, FirstSequenceConfiguresAndMeasures) {
		m_module.start();
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Lsm6dsv16x) && msg.enabled &&
			           (msg.intervalMs == Lsm6dsv16xModule::kDefaultIntervalMs);
		    }));
		testpsal::runTimeouts(m_timeoutManager, m_module);
		ready(m_module);
		EXPECT_TRUE(isTransfer(0U, {0x0FU}, 1U)); // WHO_AM_I

		done(m_module, I2c1Bus::Result::Ok, {0x70U});
		EXPECT_TRUE(isTransfer(1U, {0x15U, 0b0'000'0011U}, 0U)); // CTRL6: +-1000 dps
		done(m_module, I2c1Bus::Result::Ok);
		EXPECT_TRUE(isTransfer(2U, {0x17U, 0b000'0'0'0'01U}, 0U)); // CTRL8: +-4 g
		done(m_module, I2c1Bus::Result::Ok);
		// CTRL1, CTRL2: 60 Hz high performance; CTRL3: BDU, IF_INC
		EXPECT_TRUE(isTransfer(3U, {0x10U, 0b0'000'0101U, 0b0'000'0101U, 0b0'1'000'1'0'0U}, 0U));
		done(m_module, I2c1Bus::Result::Ok);
		EXPECT_TRUE(m_module.isConfigured());
		EXPECT_TRUE(isTransfer(4U, {0x22U}, 12U)); // OUTX_L_G .. OUTZ_H_A

		// gyro: 100, -200, 0 LSB; accelerometer: 8197, -82, 5 LSB
		done(m_module, I2c1Bus::Result::Ok,
		     {0x64U, 0x00U, 0x38U, 0xFFU, 0x00U, 0x00U, 0x05U, 0x20U, 0xAEU, 0xFFU, 0x05U, 0x00U});
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MotionMeasured>(
		    config::ModuleId::ConsoleModule, [](messages::MotionMeasured const& msg) {
			    return (msg.angularRateMdps[0U] == 3500) && (msg.angularRateMdps[1U] == -7000) &&
			           (msg.angularRateMdps[2U] == 0) && (msg.accelerationMg[0U] == 1000) &&
			           (msg.accelerationMg[1U] == -10) && (msg.accelerationMg[2U] == 1);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_FALSE(m_bus.isOwner(kModuleId)); // released
	}

	// Covers the generated handleRawMsg() of this module; the behaviour is tested in Stts22hModuleTest.
	TEST_F(Lsm6dsv16xModuleTest, SettingsMessagesReachTheModule) {
		m_module.start();
		testpsal::state().sentMsgs = testsupport::MsgSpy {};
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementInterval {250U});
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {false});
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Lsm6dsv16x) && msg.enabled && (msg.intervalMs == 250U);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Lsm6dsv16x) && !msg.enabled && (msg.intervalMs == 250U);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(Lsm6dsv16xModuleTest, WrongIdReportsFailureForLsm6dsv16x) {
		m_module.start();
		testpsal::runTimeouts(m_timeoutManager, m_module);
		ready(m_module);
		done(m_module, I2c1Bus::Result::Ok, {0x22U}); // the LSM6DSO16IS id

		static_cast<void>(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& /*msg*/) { return true; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SensorFailed>(
		    config::ModuleId::ConsoleModule, [](messages::SensorFailed const& msg) {
			    return (msg.sensor == messages::Sensor::Lsm6dsv16x) && (msg.fault == messages::SensorFault::WrongId);
		    }));
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
	}
} // namespace
