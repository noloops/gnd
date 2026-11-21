// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/Stts22hModule.h"

#include "minerva/Dispatcher.h"

#include "app/AppAsserts.h"

#include "config/ModuleId.h"

// STTS22H on the X-NUCLEO-IKS4A1 (datasheet STTS22H).

namespace app {

	namespace {
		constexpr std::uint8_t kAddress {0x38U}; // 7-bit address (ST driver: STTS22H_I2C_ADD_H = 0x71 with R/W bit)

		/// Temperature in 1/100 degree Celsius (two's complement, LSB = 0.01 degree Celsius).
		std::int16_t toCentiCelsius(std::uint8_t const low, std::uint8_t const high) noexcept {
			std::int32_t const raw {(static_cast<std::int32_t>(high) << 8U) | static_cast<std::int32_t>(low)};
			return static_cast<std::int16_t>((raw >= 0x8000) ? (raw - 0x10000) : raw);
		}
	} // namespace

	Stts22hModule::Stts22hModule(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept
	    : SensorModule {Config {config::ModuleId::Stts22hModule, messages::Sensor::Stts22h, kDefaultIntervalMs},
	                    timeoutManager, bus} {}

	messages::SensorFault Stts22hModule::handleInit(std::uint16_t& state,
	                                                gnd::timer::Tick& /*delayMs*/) noexcept {
		constexpr std::uint16_t kStateCheckId {1U};

		switch (state) {
			case kStateIdle: {
				// Read WHOAMI: is it an STTS22H?
				constexpr std::uint8_t kWhoAmIRegister {0x01U};
				static constexpr std::array<std::uint8_t, 1U> kReadWhoAmI {kWhoAmIRegister};
				writeRead(kAddress, kReadWhoAmI, m_whoAmI);
				state = kStateCheckId;
				break;
			}
			case kStateCheckId: {
				constexpr std::uint8_t kWhoAmIValue {0xA0U};
				if (m_whoAmI[0U] != kWhoAmIValue) {
					return messages::SensorFault::WrongId;
				}
				// - CTRL: LOW_ODR_START = 0, BDU = 1 (bytes updated together), AVG = 00, IF_ADD_INC = 1 (address
				//   increments), FREERUN = 1, TIME_OUT_DIS = 0, ONE_SHOT = 0
				constexpr std::uint8_t kCtrlValue {0b0'1'00'1'1'0'0U};
				// Write CTRL: free-running at 25 Hz.
				constexpr std::uint8_t kCtrlRegister {0x04U};
				static constexpr std::array<std::uint8_t, 2U> kWriteCtrl {kCtrlRegister, kCtrlValue};
				write(kAddress, kWriteCtrl);
				state = kStateIdle; // done once CTRL is written
				break;
			}
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}

	messages::SensorFault Stts22hModule::handleRead(std::uint16_t& state,
	                                                gnd::timer::Tick& /*delayMs*/) noexcept {
		constexpr std::uint16_t kStateReport {1U};

		switch (state) {
			case kStateIdle: {
				// Read TEMP_L_OUT .. TEMP_H_OUT in one transfer: temperature.
				constexpr std::uint8_t kTempLOutRegister {0x06U};
				static constexpr std::array<std::uint8_t, 1U> kReadTemperature {kTempLOutRegister};
				writeRead(kAddress, kReadTemperature, m_temperature);
				state = kStateReport;
				break;
			}
			case kStateReport:
				minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(
				    messages::TemperatureMeasured {toCentiCelsius(m_temperature[0U], m_temperature[1U])});
				state = kStateIdle;
				break;
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}
} // namespace app
