// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_CONSOLEMODULE_h
#define APP_MODULES_CONSOLEMODULE_h

#include <array>
#include <cstddef>

#include "minerva/DriverMsgs.h"

#include "app/messages/AppMsgs.h"
#include "app/modules/BufferUsageSource.h"

#include "config/ModuleId.h"

namespace app {

	/// Console over the serial connection (low-priority context).
	///
	/// Commands, each one a line ended with Enter (CR); the characters are echoed. The first letter selects the
	/// sensor: t = STTS22H (temperature), p = LPS22DF (pressure and temperature), h = SHT40 (humidity and
	/// temperature), m = LSM6DSV16X (acceleration and angular rate).
	/// - t+     measurement on (configures the sensor again)
	/// - t-     measurement off
	/// - t<ms>  measurement interval, e.g. t250 (the module limits it to 50 .. 1000 ms)
	/// - b      buffer peaks since the last b, as peak/capacity: high-priority messages, high-priority signals,
	///          low-priority messages (units differ, see BufferUsages; the ratio is what counts)
	/// - ?      help
	///
	/// Prints the measured values, errors and every change of the measurement settings, one line each, starting
	/// with the sensor letter (t:, p:, h:, m:).
	class ConsoleModule final {
	public:
		static constexpr std::size_t kMaxLineLength {8U};

		/// bufferUsageSource must outlive the module.
		explicit ConsoleModule(BufferUsageSource& bufferUsageSource) noexcept
		    : m_bufferUsageSource {bufferUsageSource} {}

		/// Prints the greeting and the help.
		void start() noexcept;

		void handleMsg(minerva::SerialRx const& msg) noexcept;
		void handleMsg(messages::MeasurementChanged const& msg) noexcept;
		void handleMsg(messages::TemperatureMeasured const& msg) noexcept;
		void handleMsg(messages::PressureMeasured const& msg) noexcept;
		void handleMsg(messages::HumidityMeasured const& msg) noexcept;
		void handleMsg(messages::MotionMeasured const& msg) noexcept;
		void handleMsg(messages::SensorFailed const& msg) noexcept;

		// Not copyable or movable.
		ConsoleModule(ConsoleModule const&)            = delete;
		ConsoleModule& operator=(ConsoleModule const&) = delete;
		ConsoleModule(ConsoleModule&&)                 = delete;
		ConsoleModule& operator=(ConsoleModule&&)      = delete;

	private:
		void executeLine() noexcept;

		/// Executes the rest of the line (after the sensor letter) for the sensor module kReceiver.
		template <config::ModuleId kReceiver>
		void executeSensorCommand() noexcept;

		void printBufferUsages() noexcept;
		static void printHelp() noexcept;
		static void printUnknownCommand() noexcept;

		BufferUsageSource& m_bufferUsageSource;
		std::array<char, kMaxLineLength> m_line {};
		std::size_t m_length {0U};
		bool m_tooLong {false}; // the line has more than kMaxLineLength characters
	};
} // namespace app

#endif // APP_MODULES_CONSOLEMODULE_h
