// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of Lps22dfModule with the real app::I2c1Bus on top of the mocked psal::I2c1 (support/TestPsal). The
// sequence is the same as in Stts22hModule and tested in detail there (Stts22hModuleTest); here only what differs:
// the bytes on the bus, the conversion and the reports with Sensor::Lps22df.

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/Lps22dfModule.h"

#include "support/TestPsal.h"

namespace {
	using app::I2c1Bus;
	using app::Lps22dfModule;
	using gnd::timer::TimeoutManager;

	constexpr config::ModuleId kModuleId {config::ModuleId::Lps22dfModule};
	constexpr std::uint8_t kAddress {0x5DU};

	void ready(Lps22dfModule& module) {
		ASSERT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
		testpsal::deliverSignal(module, kModuleId, config::SignalId::I2c1Ready);
	}

	void done(Lps22dfModule& module, I2c1Bus::Result const result, std::vector<std::uint8_t> const& rx = {}) {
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
		if ((transfer.moduleId != kModuleId) || (transfer.address != kAddress) || (transfer.tx != tx) || (transfer.rxLength != rxLength)) {
			return ::testing::AssertionFailure() << "transfer " << index << " differs";
		}
		return ::testing::AssertionSuccess();
	}

	class Lps22dfModuleTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}

		TimeoutManager m_timeoutManager {};
		I2c1Bus m_bus {};
		Lps22dfModule m_module {m_timeoutManager, m_bus};
	};

	TEST_F(Lps22dfModuleTest, FirstSequenceConfiguresAndMeasures) {
		m_module.start();
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Lps22df) && msg.enabled &&
			           (msg.intervalMs == Lps22dfModule::kDefaultIntervalMs);
		    }));
		testpsal::runTimeouts(m_timeoutManager, m_module);
		ready(m_module);
		EXPECT_TRUE(isTransfer(0U, {0x0FU}, 1U)); // WHO_AM_I

		done(m_module, I2c1Bus::Result::Ok, {0xB4U});
		// CTRL_REG1 (25 Hz), CTRL_REG2 (BDU), CTRL_REG3 (IF_ADD_INC) in one transfer
		EXPECT_TRUE(isTransfer(1U, {0x10U, 0b0'0100'000U, 0b0'0'0'0'1'0'0'0U, 0b0000'0'0'0'1U}, 0U));

		done(m_module, I2c1Bus::Result::Ok);
		EXPECT_TRUE(isTransfer(2U, {0x28U}, 5U)); // PRESS_OUT_XL .. TEMP_OUT_H

		// 967.12 hPa = 3961324 / 4096 (0x3C71EC), -1.50 degree Celsius = -150 (0xFF6A)
		done(m_module, I2c1Bus::Result::Ok, {0xECU, 0x71U, 0x3CU, 0x6AU, 0xFFU});
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::PressureMeasured>(
		    config::ModuleId::ConsoleModule, [](messages::PressureMeasured const& msg) {
			    return (msg.pressurePa == 96712) && (msg.centiCelsius == -150);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_FALSE(m_bus.isOwner(kModuleId)); // released
		EXPECT_TRUE(m_module.isConfigured());
	}

	// Covers the generated handleRawMsg() of this module; the behaviour is tested in Stts22hModuleTest.
	TEST_F(Lps22dfModuleTest, SettingsMessagesReachTheModule) {
		m_module.start();
		testpsal::state().sentMsgs = testsupport::MsgSpy {};
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementInterval {250U});
		testpsal::deliver<kModuleId>(m_module, messages::SetMeasurementEnabled {false});
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Lps22df) && msg.enabled && (msg.intervalMs == 250U);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& msg) {
			    return (msg.sensor == messages::Sensor::Lps22df) && !msg.enabled && (msg.intervalMs == 250U);
		    }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(Lps22dfModuleTest, WrongIdReportsFailureForLps22df) {
		m_module.start();
		testpsal::runTimeouts(m_timeoutManager, m_module);
		ready(m_module);
		done(m_module, I2c1Bus::Result::Ok, {0xA0U}); // the STTS22H id

		static_cast<void>(testpsal::state().sentMsgs.verifyNext<messages::MeasurementChanged>(
		    config::ModuleId::ConsoleModule, [](messages::MeasurementChanged const& /*msg*/) { return true; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SensorFailed>(
		    config::ModuleId::ConsoleModule, [](messages::SensorFailed const& msg) {
			    return (msg.sensor == messages::Sensor::Lps22df) && (msg.fault == messages::SensorFault::WrongId);
		    }));
		EXPECT_FALSE(m_bus.isOwner(kModuleId)); // released
		EXPECT_FALSE(m_module.isConfigured());
	}
} // namespace
