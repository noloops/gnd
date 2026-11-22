// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of the rules of app::SensorModule with a fake sensor whose hooks are set per test. The real sensor modules
// (Stts22hModuleTest, Lps22dfModuleTest, Sht40ModuleTest) cover the normal sequences; here: pause without a transfer,
// initialization again after an error, and the asserts on wrong use of a hook.

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "gnd/Dispatch.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/AppAsserts.h"
#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/SensorModule.h"

#include "support/AssertPattern.h"
#include "support/TestPsal.h"

namespace {
	using app::I2c1Bus;
	using gnd::timer::Tick;
	using gnd::timer::TimeoutManager;
	using messages::SensorFault;

	constexpr config::ModuleId kModuleId {config::ModuleId::Stts22hModule}; // a user of I2c1Bus
	constexpr std::uint16_t kIntervalMs {100U};

	/// Sensor module whose hooks are given by the test. handleInit() completes right away unless initHook is set.
	class FakeSensor final : public app::SensorModule {
	public:
		using Hook = std::function<SensorFault(FakeSensor& sensor, std::uint16_t& state, Tick& delayMs)>;

		FakeSensor(TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept
		    : SensorModule {Config {kModuleId, messages::Sensor::Stts22h, kIntervalMs}, timeoutManager, bus} {}

		void startWrite() noexcept {
			write(0x10U, kCommand);
		}

		void startRead() noexcept {
			read(0x10U, m_rx);
		}

		static constexpr std::uint16_t kIdle {kStateIdle};

		Hook initHook {};
		Hook readHook {};
		std::uint32_t initCalls {0U};
		std::uint32_t readCalls {0U};

	private:
		static constexpr std::array<std::uint8_t, 1U> kCommand {0x01U};

		SensorFault handleInit(std::uint16_t& state, Tick& delayMs) noexcept final {
			++initCalls;
			if (initHook) {
				return initHook(*this, state, delayMs);
			}
			state = kStateIdle;
			return SensorFault::None;
		}

		SensorFault handleRead(std::uint16_t& state, Tick& delayMs) noexcept final {
			++readCalls;
			return readHook(*this, state, delayMs);
		}

		std::array<std::uint8_t, 2U> m_rx {};
	};

	std::string hookMisusePattern() {
		return testsupport::assertPattern(config::ScopeId::AppScope,
		                                  static_cast<std::uint32_t>(app::AppAssertId::SensorHookMisuse));
	}

	class SensorModuleTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}

		void runTimeouts() {
			testpsal::runTimeouts(m_timeoutManager, m_sensor);
		}

		/// start(), then the measure timer requests the bus and the module receives I2c1Ready.
		void startAndGrantBus() {
			m_sensor.start();
			testpsal::state().sentMsgs = testsupport::MsgSpy {};
			runTimeouts();
			ready();
		}

		void ready() {
			ASSERT_TRUE(testpsal::verifyNextSignal(kModuleId, config::SignalId::I2c1Ready));
			testpsal::deliverSignal(m_sensor, kModuleId, config::SignalId::I2c1Ready);
		}

		void done(std::vector<std::uint8_t> const& rx) {
			testpsal::completeTransfer(psal::I2c1::Result::Ok, rx);
			testpsal::deliverSignal(m_sensor, kModuleId, config::SignalId::I2c1Done);
		}

		TimeoutManager m_timeoutManager {};
		I2c1Bus m_bus {};
		FakeSensor m_sensor {m_timeoutManager, m_bus};
	};

	TEST_F(SensorModuleTest, PauseWithoutTransferReleasesBusAndRequestsItAgain) {
		constexpr std::uint16_t kStateAfterPause {1U};
		m_sensor.readHook = [](FakeSensor& /*sensor*/, std::uint16_t& state, Tick& delayMs) {
			state = (state == FakeSensor::kIdle) ? kStateAfterPause : FakeSensor::kIdle;
			delayMs = (state == kStateAfterPause) ? 5U : 0U;
			return SensorFault::None;
		};
		startAndGrantBus();
		EXPECT_EQ(m_sensor.initCalls, 1U);
		EXPECT_EQ(m_sensor.readCalls, 1U);
		EXPECT_FALSE(m_bus.isOwner(kModuleId)); // released during the pause

		testpsal::advanceTick(4U);
		runTimeouts();
		EXPECT_TRUE(testpsal::state().sentSignals.empty());
		testpsal::advanceTick(1U);
		runTimeouts();
		ready();
		EXPECT_EQ(m_sensor.readCalls, 2U); // called again with kStateAfterPause, completes
		EXPECT_FALSE(m_bus.isOwner(kModuleId));
		EXPECT_TRUE(testpsal::state().transfers.empty());
	}

	TEST_F(SensorModuleTest, ErrorResetsStateAndInitializesAgain) {
		constexpr std::uint16_t kStateCheck {1U};
		bool failNext {true};
		m_sensor.readHook = [&failNext](FakeSensor& sensor, std::uint16_t& state, Tick& /*delayMs*/) {
			if (state == FakeSensor::kIdle) {
				sensor.startRead();
				state = kStateCheck;
				return SensorFault::None;
			}
			if (failNext) {
				failNext = false;
				return SensorFault::Crc; // state stays kStateCheck: the base resets it
			}
			state = FakeSensor::kIdle;
			return SensorFault::None;
		};
		startAndGrantBus();
		done({0x00U, 0x00U}); // the 2 bytes of startRead()
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SensorFailed>(
		    config::ModuleId::ConsoleModule,
		    [](messages::SensorFailed const& msg) { return msg.fault == SensorFault::Crc; }));
		EXPECT_FALSE(m_sensor.isConfigured());
		EXPECT_FALSE(m_bus.isOwner(kModuleId));

		testpsal::advanceTick(kIntervalMs);
		runTimeouts();
		ready();
		EXPECT_EQ(m_sensor.initCalls, 2U); // initialized again
		EXPECT_EQ(m_sensor.readCalls, 3U); // read starts again with kStateIdle
		done({0x00U, 0x00U}); // the 2 bytes of startRead()
		EXPECT_TRUE(m_sensor.isConfigured());
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST(SensorModuleDeathTest, SecondTransferInOneCallAsserts) {
		testpsal::reset();
		TimeoutManager timeoutManager {};
		I2c1Bus bus {};
		FakeSensor sensor {timeoutManager, bus};
		sensor.readHook = [](FakeSensor& fake, std::uint16_t& state, Tick& /*delayMs*/) {
			fake.startWrite();
			fake.startRead();
			state = 1U;
			return SensorFault::None;
		};
		sensor.start();
		gnd::timer::TimeoutElement timeout {};
		ASSERT_TRUE(timeoutManager.nextTimeout(gnd::timer::getTick(), timeout));
		gnd::dispatch(timeout, sensor); // requests the bus
		EXPECT_DEATH(testpsal::deliverSignal(sensor, kModuleId, config::SignalId::I2c1Ready), hookMisusePattern());
	}

	TEST(SensorModuleDeathTest, ErrorTogetherWithTransferAsserts) {
		testpsal::reset();
		TimeoutManager timeoutManager {};
		I2c1Bus bus {};
		FakeSensor sensor {timeoutManager, bus};
		sensor.readHook = [](FakeSensor& fake, std::uint16_t& /*state*/, Tick& /*delayMs*/) {
			fake.startRead();
			return SensorFault::WrongId;
		};
		sensor.start();
		gnd::timer::TimeoutElement timeout {};
		ASSERT_TRUE(timeoutManager.nextTimeout(gnd::timer::getTick(), timeout));
		gnd::dispatch(timeout, sensor); // requests the bus
		EXPECT_DEATH(testpsal::deliverSignal(sensor, kModuleId, config::SignalId::I2c1Ready), hookMisusePattern());
	}

	TEST(SensorModuleDeathTest, PauseWithIdleStateAsserts) {
		testpsal::reset();
		TimeoutManager timeoutManager {};
		I2c1Bus bus {};
		FakeSensor sensor {timeoutManager, bus};
		sensor.readHook = [](FakeSensor& /*fake*/, std::uint16_t& state, Tick& delayMs) {
			state = FakeSensor::kIdle; // complete, but with a pause
			delayMs = 5U;
			return SensorFault::None;
		};
		sensor.start();
		gnd::timer::TimeoutElement timeout {};
		ASSERT_TRUE(timeoutManager.nextTimeout(gnd::timer::getTick(), timeout));
		gnd::dispatch(timeout, sensor);
		EXPECT_DEATH(testpsal::deliverSignal(sensor, kModuleId, config::SignalId::I2c1Ready), hookMisusePattern());
	}
} // namespace
