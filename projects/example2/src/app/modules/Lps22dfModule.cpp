// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/Lps22dfModule.h"

#include "minerva/Dispatcher.h"

#include "app/AppAsserts.h"

#include "config/ModuleId.h"

// LPS22DF on the X-NUCLEO-IKS4A1 (datasheet LPS22DF).

namespace app {

	namespace {
		constexpr std::uint8_t kAddress {0x5DU}; // 7-bit address (ST driver: LPS22DF_I2C_ADD_H = 0xBB with R/W bit)

		/// Pressure in Pa from the 24-bit two's complement value (LSB = 1/4096 hPa), rounded.
		std::int32_t toPa(std::uint8_t const xl, std::uint8_t const l, std::uint8_t const h) noexcept {
			constexpr std::int32_t kLsbPerHpa {4096};
			constexpr std::int32_t kPaPerHpa {100};
			std::int32_t raw {(static_cast<std::int32_t>(h) << 16U) | (static_cast<std::int32_t>(l) << 8U) |
			                  static_cast<std::int32_t>(xl)};
			if (raw >= 0x800000) {
				raw -= 0x1000000;
			}
			std::int32_t const half {(raw >= 0) ? (kLsbPerHpa / 2) : -(kLsbPerHpa / 2)};
			return ((raw * kPaPerHpa) + half) / kLsbPerHpa; // |raw * 100| < 2^30, no overflow
		}

		/// Temperature in 1/100 degree Celsius (two's complement, LSB = 0.01 degree Celsius).
		std::int16_t toCentiCelsius(std::uint8_t const low, std::uint8_t const high) noexcept {
			std::int32_t const raw {(static_cast<std::int32_t>(high) << 8U) | static_cast<std::int32_t>(low)};
			return static_cast<std::int16_t>((raw >= 0x8000) ? (raw - 0x10000) : raw);
		}
	} // namespace

	Lps22dfModule::Lps22dfModule(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept
	    : SensorModule {Config {config::ModuleId::Lps22dfModule, messages::Sensor::Lps22df, kDefaultIntervalMs},
	                    timeoutManager, bus} {}

	messages::SensorFault Lps22dfModule::handleInit(std::uint16_t& state,
	                                                gnd::timer::Tick& /*delayMs*/) noexcept {
		constexpr std::uint16_t kStateCheckId {1U};

		switch (state) {
			case kStateIdle: {
				// Read WHO_AM_I: is it an LPS22DF?
				constexpr std::uint8_t kWhoAmIRegister {0x0FU};
				static constexpr std::array<std::uint8_t, 1U> kReadWhoAmI {kWhoAmIRegister};
				writeRead(kAddress, kReadWhoAmI, m_whoAmI);
				state = kStateCheckId;
				break;
			}
			case kStateCheckId: {
				constexpr std::uint8_t kWhoAmIValue {0xB4U};
				if (m_whoAmI[0U] != kWhoAmIValue) {
					return messages::SensorFault::WrongId;
				}
				// - CTRL_REG1: 0, ODR = 0100 (25 Hz), AVG = 000 (4 samples averaged)
				constexpr std::uint8_t kCtrlReg1Value {0b0'0100'000U};
				// - CTRL_REG2: BOOT = 0, 0, LFPF_CFG = 0, EN_LPFP = 0, BDU = 1 (bytes updated together), SWRESET = 0,
				//   0, ONESHOT = 0
				constexpr std::uint8_t kCtrlReg2Value {0b0'0'0'0'1'0'0'0U};
				// - CTRL_REG3: 0000, INT_H_L = 0, 0, PP_OD = 0, IF_ADD_INC = 1 (address increments, reset value)
				constexpr std::uint8_t kCtrlReg3Value {0b0000'0'0'0'1U};
				// Write CTRL_REG1 .. CTRL_REG3 in one transfer: 25 Hz, 4 samples averaged.
				constexpr std::uint8_t kCtrlReg1Register {0x10U};
				static constexpr std::array<std::uint8_t, 4U> kWriteCtrl {kCtrlReg1Register, kCtrlReg1Value,
				                                                          kCtrlReg2Value, kCtrlReg3Value};
				write(kAddress, kWriteCtrl);
				state = kStateIdle; // done once CTRL_REG1 .. CTRL_REG3 are written
				break;
			}
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}

	messages::SensorFault Lps22dfModule::handleRead(std::uint16_t& state,
	                                                gnd::timer::Tick& /*delayMs*/) noexcept {
		constexpr std::uint16_t kStateReport {1U};

		switch (state) {
			case kStateIdle: {
				// Read PRESS_OUT_XL .. TEMP_OUT_H in one transfer: pressure and temperature.
				constexpr std::uint8_t kPressOutXlRegister {0x28U};
				static constexpr std::array<std::uint8_t, 1U> kReadData {kPressOutXlRegister};
				writeRead(kAddress, kReadData, m_data);
				state = kStateReport;
				break;
			}
			case kStateReport:
				minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(messages::PressureMeasured {
				    toPa(m_data[0U], m_data[1U], m_data[2U]), toCentiCelsius(m_data[3U], m_data[4U])});
				state = kStateIdle;
				break;
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}
} // namespace app
