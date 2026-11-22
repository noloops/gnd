// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include "minerva/DriverMsgs.h"

#include "app/messages/AppMsgs.h"
#include "app/modules/ConsoleModule.h"

#include "support/TestPsal.h"

namespace {
	using app::ConsoleModule;
	using minerva::SerialRx;

	constexpr config::ModuleId kModuleId {config::ModuleId::ConsoleModule};

	void type(ConsoleModule& console, std::string const& text) {
		for (char const character : text) {
			testpsal::deliver<kModuleId>(console, SerialRx {static_cast<std::uint8_t>(character)});
		}
	}

	/// Returns fixed buffer usages and counts the queries.
	class FakeBufferUsageSource final : public app::BufferUsageSource {
	public:
		void takeBufferUsages(app::BufferUsages& usages) noexcept final {
			usages = app::BufferUsages {{48U, 256U}, {3U, 8U}, {9U, 512U}};
			++queries;
		}

		std::uint32_t queries {0U};
	};

	class ConsoleModuleTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
		}

		FakeBufferUsageSource m_bufferUsageSource {};
		ConsoleModule m_console {m_bufferUsageSource};
	};

	TEST_F(ConsoleModuleTest, BufferCommandPrintsPeakAndCapacity) {
		type(m_console, "b\r");
		EXPECT_EQ(m_bufferUsageSource.queries, 1U);
		EXPECT_EQ(testpsal::state().serialOutput, "b\r\nb: high msg 48/256, high sig 3/8, low msg 9/512\r\n");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(ConsoleModuleTest, BufferCommandTakesNoArguments) {
		type(m_console, "b1\r");
		EXPECT_EQ(m_bufferUsageSource.queries, 0U);
		EXPECT_EQ(testpsal::state().serialOutput, "b1\r\nunknown command, ? for help\r\n");
	}

	TEST_F(ConsoleModuleTest, StartPrintsGreetingAndHelp) {
		m_console.start();
		EXPECT_NE(testpsal::state().serialOutput.find("example2"), std::string::npos);
		EXPECT_NE(testpsal::state().serialOutput.find("t+"), std::string::npos);
	}

	TEST_F(ConsoleModuleTest, OnOffAndIntervalCommands) {
		type(m_console, "t+\rt-\rt250\r");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementEnabled>(
		    config::ModuleId::Stts22hModule, [](messages::SetMeasurementEnabled const& msg) { return msg.enabled; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementEnabled>(
		    config::ModuleId::Stts22hModule, [](messages::SetMeasurementEnabled const& msg) { return !msg.enabled; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementInterval>(
		    config::ModuleId::Stts22hModule,
		    [](messages::SetMeasurementInterval const& msg) { return msg.intervalMs == 250U; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		EXPECT_EQ(testpsal::state().serialOutput, "t+\r\nt-\r\nt250\r\n"); // echo
	}

	TEST_F(ConsoleModuleTest, LetterSelectsSensorModule) {
		type(m_console, "p-\rp100\r");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementEnabled>(
		    config::ModuleId::Lps22dfModule, [](messages::SetMeasurementEnabled const& msg) { return !msg.enabled; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementInterval>(
		    config::ModuleId::Lps22dfModule,
		    [](messages::SetMeasurementInterval const& msg) { return msg.intervalMs == 100U; }));
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
	}

	TEST_F(ConsoleModuleTest, LargeIntervalIsCappedAtInputRange) {
		type(m_console, "t9999999\r");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementInterval>(
		    config::ModuleId::Stts22hModule,
		    [](messages::SetMeasurementInterval const& msg) { return msg.intervalMs == 0xFFFFU; }));
	}

	TEST_F(ConsoleModuleTest, BackspaceRemovesLastCharacter) {
		type(m_console, "t+x\b\r");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementEnabled>(
		    config::ModuleId::Stts22hModule, [](messages::SetMeasurementEnabled const& msg) { return msg.enabled; }));
	}

	TEST_F(ConsoleModuleTest, UnknownAndTooLongCommandsAreRejected) {
		type(m_console, "x\rt\rt2x\rt123456789\r\r");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNoMoreMsgs());
		std::string const& output {testpsal::state().serialOutput};
		std::size_t count {0U};
		for (std::size_t position {output.find("unknown command")}; position != std::string::npos;
		     position = output.find("unknown command", position + 1U)) {
			++count;
		}
		EXPECT_EQ(count, 4U); // the empty line is ignored
	}

	TEST_F(ConsoleModuleTest, HelpCommand) {
		type(m_console, "?\r");
		EXPECT_NE(testpsal::state().serialOutput.find("t<ms>"), std::string::npos);
	}

	TEST_F(ConsoleModuleTest, PrintsTemperature) {
		testpsal::deliver<kModuleId>(m_console, messages::TemperatureMeasured {2345});
		testpsal::deliver<kModuleId>(m_console, messages::TemperatureMeasured {-5});
		testpsal::deliver<kModuleId>(m_console, messages::TemperatureMeasured {-1210});
		EXPECT_EQ(testpsal::state().serialOutput,
		          "t: T = 23.45 C\r\nt: T = -0.05 C\r\nt: T = -12.10 C\r\n");
	}

	TEST_F(ConsoleModuleTest, PrintsTemperatureAndPressureOnOneLine) {
		testpsal::deliver<kModuleId>(m_console, messages::PressureMeasured {96712, 2341});
		EXPECT_EQ(testpsal::state().serialOutput, "p: T = 23.41 C, p = 967.12 hPa\r\n");
	}

	TEST_F(ConsoleModuleTest, PrintsTemperatureAndHumidityOnOneLine) {
		testpsal::deliver<kModuleId>(m_console, messages::HumidityMeasured {2338, 4520U});
		EXPECT_EQ(testpsal::state().serialOutput, "h: T = 23.38 C, RH = 45.20 %\r\n");
	}

	TEST_F(ConsoleModuleTest, PrintsAccelerationAndAngularRateOnOneLine) {
		testpsal::deliver<kModuleId>(m_console,
		                             messages::MotionMeasured {{12, -5, 1002}, {120, -1146880, 0}});
		EXPECT_EQ(testpsal::state().serialOutput, "m: a = 12 -5 1002 mg, g = 120 -1146880 0 mdps\r\n");
	}

	TEST_F(ConsoleModuleTest, LetterMSelectsLsm6dsv16xModule) {
		type(m_console, "m100\r");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementInterval>(
		    config::ModuleId::Lsm6dsv16xModule,
		    [](messages::SetMeasurementInterval const& msg) { return msg.intervalMs == 100U; }));
	}

	TEST_F(ConsoleModuleTest, LetterHSelectsSht40Module) {
		type(m_console, "h+\r");
		EXPECT_TRUE(testpsal::state().sentMsgs.verifyNext<messages::SetMeasurementEnabled>(
		    config::ModuleId::Sht40Module, [](messages::SetMeasurementEnabled const& msg) { return msg.enabled; }));
		testpsal::deliver<kModuleId>(m_console,
		                             messages::SensorFailed {messages::Sensor::Sht40, messages::SensorFault::Crc});
		EXPECT_EQ(testpsal::state().serialOutput, "h+\r\nh: SHT40, error: crc error\r\n");
	}

	TEST_F(ConsoleModuleTest, PrintsSettingsAndFailures) {
		using messages::Sensor;
		testpsal::deliver<kModuleId>(m_console, messages::MeasurementChanged {Sensor::Stts22h, true, 250U});
		testpsal::deliver<kModuleId>(m_console, messages::MeasurementChanged {Sensor::Lps22df, false, 50U});
		testpsal::deliver<kModuleId>(m_console, messages::SensorFailed {Sensor::Stts22h, messages::SensorFault::Nack});
		testpsal::deliver<kModuleId>(m_console,
		                             messages::SensorFailed {Sensor::Lps22df, messages::SensorFault::WrongId});
		EXPECT_EQ(testpsal::state().serialOutput,
		          "t: STTS22H, on, 250 ms\r\np: LPS22DF, off, 50 ms\r\nt: STTS22H, error: no answer\r\n"
		          "p: LPS22DF, error: wrong id\r\n");
	}
} // namespace
