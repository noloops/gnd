// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/Sht40Module.h"

#include "minerva/Dispatcher.h"

#include "app/AppAsserts.h"

#include "config/ModuleId.h"

// SHT40 on the X-NUCLEO-IKS4A1 (datasheet SHT4x). It has no registers: it receives a command, needs some time and
// then sends its answer (two 16-bit values, each followed by a CRC).

namespace app {

	namespace {
		constexpr std::uint8_t kAddress {0x44U}; // 7-bit address (ST driver: SHT40AD1B_I2C_ADDRESS = 0x89 with R/W bit)

		/// CRC-8 of a 16-bit value: polynomial 0x31 (x^8 + x^5 + x^4 + 1), initial value 0xFF, no final XOR.
		/// Datasheet example: 0xBE 0xEF -> 0x92.
		std::uint8_t crc8(std::uint8_t const msb, std::uint8_t const lsb) noexcept {
			constexpr std::uint8_t kPolynomial {0x31U};
			constexpr std::uint8_t kTopBit {0x80U};
			std::array<std::uint8_t, 2U> const data {msb, lsb};
			std::uint8_t crc {0xFFU};
			for (std::uint8_t const byte : data) {
				crc ^= byte;
				for (std::uint32_t bit {0U}; bit < 8U; ++bit) {
					crc = ((crc & kTopBit) != 0U) ? static_cast<std::uint8_t>((crc << 1U) ^ kPolynomial)
					                              : static_cast<std::uint8_t>(crc << 1U);
				}
			}
			return crc;
		}

		/// true if both 16-bit values of an answer have the right CRC.
		bool isCrcOk(std::array<std::uint8_t, 6U> const& answer) noexcept {
			return (crc8(answer[0U], answer[1U]) == answer[2U]) && (crc8(answer[3U], answer[4U]) == answer[5U]);
		}

		std::int32_t toRaw(std::uint8_t const msb, std::uint8_t const lsb) noexcept {
			return (static_cast<std::int32_t>(msb) << 8U) | static_cast<std::int32_t>(lsb);
		}

		/// Datasheet: T = -45 + 175 * raw / 65535 degree Celsius, here in 1/100 and rounded.
		std::int16_t toCentiCelsius(std::int32_t const raw) noexcept {
			constexpr std::int32_t kFullScale {65535};
			return static_cast<std::int16_t>((((17500 * raw) + (kFullScale / 2)) / kFullScale) - 4500);
		}

		/// Datasheet: RH = -6 + 125 * raw / 65535 %, limited to 0 .. 100 %, here in 1/100 and rounded.
		std::uint16_t toCentiPercent(std::int32_t const raw) noexcept {
			constexpr std::int32_t kFullScale {65535};
			constexpr std::int32_t kMax {10000};
			std::int32_t value {(((12500 * raw) + (kFullScale / 2)) / kFullScale) - 600};
			if (value < 0) {
				value = 0;
			} else if (value > kMax) {
				value = kMax;
			} else {
				// in range
			}
			return static_cast<std::uint16_t>(value);
		}
	} // namespace

	Sht40Module::Sht40Module(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept
	    : SensorModule {Config {config::ModuleId::Sht40Module, messages::Sensor::Sht40, kDefaultIntervalMs},
	                    timeoutManager, bus} {}

	messages::SensorFault Sht40Module::handleInit(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept {
		constexpr std::uint16_t kStateReadSerialNumber {1U};
		constexpr std::uint16_t kStateCheckSerialNumber {2U};

		switch (state) {
			case kStateIdle: {
				// Write command "read serial number": the answer follows after kCommandTimeMs.
				static constexpr std::array<std::uint8_t, 1U> kReadSerialNumber {0x89U};
				write(kAddress, kReadSerialNumber);
				delayMs = kCommandTimeMs;
				state = kStateReadSerialNumber;
				break;
			}
			case kStateReadSerialNumber:
				// Read the answer: serial number, two 16-bit values with CRC.
				read(kAddress, m_answer);
				state = kStateCheckSerialNumber;
				break;
			case kStateCheckSerialNumber:
				// The SHT40 has no WHOAMI: a serial number with the right CRC identifies it.
				if (!isCrcOk(m_answer)) {
					return messages::SensorFault::Crc;
				}
				state = kStateIdle;
				break;
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}

	messages::SensorFault Sht40Module::handleRead(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept {
		constexpr std::uint16_t kStateReadAnswer {1U};
		constexpr std::uint16_t kStateReport {2U};

		switch (state) {
			case kStateIdle: {
				// Write command "measure with high repeatability": the answer follows after kCommandTimeMs.
				static constexpr std::array<std::uint8_t, 1U> kMeasureHighRepeatability {0xFDU};
				write(kAddress, kMeasureHighRepeatability);
				delayMs = kCommandTimeMs;
				state = kStateReadAnswer;
				break;
			}
			case kStateReadAnswer:
				// Read the answer: temperature and humidity, two 16-bit values with CRC.
				read(kAddress, m_answer);
				state = kStateReport;
				break;
			case kStateReport:
				if (!isCrcOk(m_answer)) {
					return messages::SensorFault::Crc;
				}
				minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(
				    messages::HumidityMeasured {toCentiCelsius(toRaw(m_answer[0U], m_answer[1U])),
				                                toCentiPercent(toRaw(m_answer[3U], m_answer[4U]))});
				state = kStateIdle;
				break;
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}
} // namespace app
