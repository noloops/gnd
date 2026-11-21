// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/ConsoleModule.h"

#include <cstdint>

#include "minerva/Dispatcher.h"

#include "psal/SerialPort.h"

#include "app/modules/TextBuffer.h"

namespace app {

	namespace {
		// The letter that selects the sensor in the commands (executeLine()) and starts every answer about it
		// (sensorLetter()).
		constexpr char kStts22hLetter {'t'};
		constexpr char kLps22dfLetter {'p'};
		constexpr char kSht40Letter {'h'};
		constexpr char kLsm6dsv16xLetter {'m'};

		/// The letter that selects the sensor in the commands; every answer about the sensor starts with it.
		char sensorLetter(messages::Sensor const sensor) noexcept {
			switch (sensor) {
				case messages::Sensor::Stts22h:
					return kStts22hLetter;
				case messages::Sensor::Lps22df:
					return kLps22dfLetter;
				case messages::Sensor::Sht40:
					return kSht40Letter;
				case messages::Sensor::Lsm6dsv16x:
					return kLsm6dsv16xLetter;
				default:
					break;
			}
			return '?';
		}

		char const* sensorName(messages::Sensor const sensor) noexcept {
			switch (sensor) {
				case messages::Sensor::Stts22h:
					return "STTS22H";
				case messages::Sensor::Lps22df:
					return "LPS22DF";
				case messages::Sensor::Sht40:
					return "SHT40";
				case messages::Sensor::Lsm6dsv16x:
					return "LSM6DSV16X";
				default:
					break;
			}
			return "?";
		}

		char const* faultText(messages::SensorFault const fault) noexcept {
			switch (fault) {
				case messages::SensorFault::Nack:
					return "no answer";
				case messages::SensorFault::BusError:
					return "bus error";
				case messages::SensorFault::WrongId:
					return "wrong id";
				case messages::SensorFault::Crc:
					return "crc error";
				default:
					break;
			}
			return "unknown";
		}

		/// Starts an answer about the sensor, e.g. "m: ".
		TextBuffer& appendPrefix(TextBuffer& line, messages::Sensor const sensor) noexcept {
			return line.append(sensorLetter(sensor)).append(": ");
		}

		/// Appends a buffer usage as "peak/capacity".
		TextBuffer& appendUsage(TextBuffer& line, BufferUsage const& usage) noexcept {
			return line.appendDecimal(static_cast<std::uint32_t>(usage.peak))
			    .append('/')
			    .appendDecimal(static_cast<std::uint32_t>(usage.capacity));
		}

		/// Appends a value in 1/100 of a unit with two decimals, e.g. -5 as "-0.05".
		void appendCenti(TextBuffer& line, std::int32_t const value) noexcept {
			constexpr std::uint32_t kCentiPerUnit {100U};
			constexpr std::uint32_t kTwoDigits {10U};
			std::uint32_t const magnitude {static_cast<std::uint32_t>((value < 0) ? -value : value)};
			std::uint32_t const fraction {magnitude % kCentiPerUnit};
			if (value < 0) {
				static_cast<void>(line.append('-'));
			}
			static_cast<void>(line.appendDecimal(magnitude / kCentiPerUnit).append('.'));
			if (fraction < kTwoDigits) {
				static_cast<void>(line.append('0'));
			}
			static_cast<void>(line.appendDecimal(fraction));
		}
	} // namespace

	void ConsoleModule::start() noexcept {
		psal::SerialPort::write("\r\ngnd example2\r\n");
		printHelp();
	}

	void ConsoleModule::handleMsg(minerva::SerialRx const& msg) noexcept {
		constexpr char kEnter {'\r'};
		constexpr char kBackspace {'\b'};
		constexpr char kDelete {'\x7F'}; // sent by many terminals for the backspace key
		constexpr char kFirstPrintable {' '};
		constexpr char kLastPrintable {'~'};

		char const character {static_cast<char>(msg.data)};
		if (character == kEnter) {
			psal::SerialPort::write("\r\n");
			if ((m_length > 0U) || m_tooLong) {
				executeLine();
			}
			m_length = 0U;
			m_tooLong = false;
		} else if ((character == kBackspace) || (character == kDelete)) {
			if ((m_length > 0U) && !m_tooLong) {
				--m_length;
				psal::SerialPort::write("\b \b");
			}
		} else if ((character >= kFirstPrintable) && (character <= kLastPrintable)) {
			if (m_length < kMaxLineLength) {
				m_line[m_length] = character;
				++m_length;
			} else {
				m_tooLong = true;
			}
			std::array<char, 2U> const echo {character, '\0'};
			psal::SerialPort::write(echo.data());
		} else {
			// Other control characters (including LF) are ignored.
		}
	}

	void ConsoleModule::handleMsg(messages::MeasurementChanged const& msg) noexcept {
		TextBuffer line {};
		static_cast<void>(appendPrefix(line, msg.sensor)
		                      .append(sensorName(msg.sensor))
		                      .append(", ")
		                      .append(msg.enabled ? "on" : "off")
		                      .append(", ")
		                      .appendDecimal(msg.intervalMs)
		                      .append(" ms\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::handleMsg(messages::TemperatureMeasured const& msg) noexcept {
		TextBuffer line {};
		static_cast<void>(appendPrefix(line, messages::Sensor::Stts22h).append("T = "));
		appendCenti(line, msg.centiCelsius);
		static_cast<void>(line.append(" C\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::handleMsg(messages::PressureMeasured const& msg) noexcept {
		TextBuffer line {};
		static_cast<void>(appendPrefix(line, messages::Sensor::Lps22df).append("T = "));
		appendCenti(line, msg.centiCelsius);
		static_cast<void>(line.append(" C, p = "));
		appendCenti(line, msg.pressurePa); // 1 Pa = 1/100 hPa
		static_cast<void>(line.append(" hPa\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::handleMsg(messages::HumidityMeasured const& msg) noexcept {
		TextBuffer line {};
		static_cast<void>(appendPrefix(line, messages::Sensor::Sht40).append("T = "));
		appendCenti(line, msg.centiCelsius);
		static_cast<void>(line.append(" C, RH = "));
		appendCenti(line, msg.centiPercent);
		static_cast<void>(line.append(" %\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::handleMsg(messages::MotionMeasured const& msg) noexcept {
		TextBuffer line {};
		static_cast<void>(appendPrefix(line, messages::Sensor::Lsm6dsv16x).append("a ="));
		for (std::int16_t const value : msg.accelerationMg) {
			static_cast<void>(line.append(' ').appendSignedDecimal(value));
		}
		static_cast<void>(line.append(" mg, g ="));
		for (std::int32_t const value : msg.angularRateMdps) {
			static_cast<void>(line.append(' ').appendSignedDecimal(value));
		}
		static_cast<void>(line.append(" mdps\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::handleMsg(messages::SensorFailed const& msg) noexcept {
		TextBuffer line {};
		static_cast<void>(appendPrefix(line, msg.sensor)
		                      .append(sensorName(msg.sensor))
		                      .append(", error: ")
		                      .append(faultText(msg.fault))
		                      .append("\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::executeLine() noexcept {
		constexpr char kHelpCommand {'?'};
		constexpr char kBufferCommand {'b'};

		if (m_tooLong) {
			printUnknownCommand();
		} else if ((m_length == 1U) && (m_line[0U] == kHelpCommand)) {
			printHelp();
		} else if ((m_length == 1U) && (m_line[0U] == kBufferCommand)) {
			printBufferUsages();
		} else if ((m_length >= 2U) && (m_line[0U] == kStts22hLetter)) {
			executeSensorCommand<config::ModuleId::Stts22hModule>();
		} else if ((m_length >= 2U) && (m_line[0U] == kLps22dfLetter)) {
			executeSensorCommand<config::ModuleId::Lps22dfModule>();
		} else if ((m_length >= 2U) && (m_line[0U] == kSht40Letter)) {
			executeSensorCommand<config::ModuleId::Sht40Module>();
		} else if ((m_length >= 2U) && (m_line[0U] == kLsm6dsv16xLetter)) {
			executeSensorCommand<config::ModuleId::Lsm6dsv16xModule>();
		} else {
			printUnknownCommand();
		}
	}

	template <config::ModuleId kReceiver>
	void ConsoleModule::executeSensorCommand() noexcept {
		constexpr char kOnCommand {'+'};
		constexpr char kOffCommand {'-'};

		if ((m_length == 2U) && (m_line[1U] == kOnCommand)) {
			minerva::Dispatcher::sendMsg<kReceiver>(messages::SetMeasurementEnabled {true});
		} else if ((m_length == 2U) && (m_line[1U] == kOffCommand)) {
			minerva::Dispatcher::sendMsg<kReceiver>(messages::SetMeasurementEnabled {false});
		} else {
			// Interval: only digits after the sensor letter.
			constexpr std::uint32_t kBase {10U};
			constexpr std::uint32_t kMaxIntervalInput {0xFFFFU};
			std::uint32_t intervalMs {0U};
			bool digitsOnly {true};
			for (std::size_t i {1U}; i < m_length; ++i) {
				char const character {m_line[i]};
				if ((character >= '0') && (character <= '9')) {
					intervalMs = (intervalMs * kBase) + static_cast<std::uint32_t>(character - '0');
					if (intervalMs > kMaxIntervalInput) {
						intervalMs = kMaxIntervalInput; // at most 7 digits fit into the line, no overflow
					}
				} else {
					digitsOnly = false;
				}
			}
			if (digitsOnly) {
				minerva::Dispatcher::sendMsg<kReceiver>(
				    messages::SetMeasurementInterval {static_cast<std::uint16_t>(intervalMs)});
			} else {
				printUnknownCommand();
			}
		}
	}

	void ConsoleModule::printBufferUsages() noexcept {
		BufferUsages usages {};
		m_bufferUsageSource.takeBufferUsages(usages);
		TextBuffer line {};
		static_cast<void>(line.append("b: high msg "));
		static_cast<void>(appendUsage(line, usages.highPrioMessages).append(", high sig "));
		static_cast<void>(appendUsage(line, usages.highPrioSignals).append(", low msg "));
		static_cast<void>(appendUsage(line, usages.lowPrioMessages).append("\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::printHelp() noexcept {
		psal::SerialPort::write("t: STTS22H, p: LPS22DF, h: SHT40, m: LSM6DSV16X\r\n"
		                        "t+: on, t-: off, t<ms>: interval (50..1000), b: buffer peaks, ?: help\r\n");
	}

	void ConsoleModule::printUnknownCommand() noexcept {
		psal::SerialPort::write("unknown command, ? for help\r\n");
	}
} // namespace app
