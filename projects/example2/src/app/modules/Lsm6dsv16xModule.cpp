// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/Lsm6dsv16xModule.h"

#include "minerva/Dispatcher.h"

#include "app/AppAsserts.h"

#include "config/ModuleId.h"

// LSM6DSV16X on the X-NUCLEO-IKS4A1 (datasheet LSM6DSV16X).

namespace app {

	namespace {
		constexpr std::uint8_t kAddress {0x6BU}; // 7-bit address (ST driver: LSM6DSV16X_I2C_ADD_H = 0xD7 with R/W bit)

		/// 16-bit two's complement value, low byte first.
		std::int32_t toRaw(std::uint8_t const low, std::uint8_t const high) noexcept {
			std::int32_t const raw {(static_cast<std::int32_t>(high) << 8U) | static_cast<std::int32_t>(low)};
			return (raw >= 0x8000) ? (raw - 0x10000) : raw;
		}

		/// Acceleration in mg, rounded.
		std::int16_t toMg(std::int32_t const raw) noexcept {
			constexpr std::int32_t kMicroGPerLsb {122}; // sensitivity at +-4 g (CTRL8): 0.122 mg/LSB
			constexpr std::int32_t kMicroPerMilli {1000};
			std::int32_t const micro {raw * kMicroGPerLsb};
			std::int32_t const half {(micro >= 0) ? (kMicroPerMilli / 2) : -(kMicroPerMilli / 2)};
			return static_cast<std::int16_t>((micro + half) / kMicroPerMilli); // |result| <= 3998
		}
	} // namespace

	Lsm6dsv16xModule::Lsm6dsv16xModule(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept
	    : SensorModule {Config {config::ModuleId::Lsm6dsv16xModule, messages::Sensor::Lsm6dsv16x, kDefaultIntervalMs},
	                    timeoutManager, bus} {}

	messages::SensorFault Lsm6dsv16xModule::handleInit(std::uint16_t& state,
	                                                   gnd::timer::Tick& /*delayMs*/) noexcept {
		constexpr std::uint16_t kStateCheckId {1U};
		constexpr std::uint16_t kStateWriteCtrl8 {2U};
		constexpr std::uint16_t kStateWriteCtrl1To3 {3U};

		switch (state) {
			case kStateIdle: {
				// Read WHO_AM_I: is it an LSM6DSV16X?
				constexpr std::uint8_t kWhoAmIRegister {0x0FU};
				static constexpr std::array<std::uint8_t, 1U> kReadWhoAmI {kWhoAmIRegister};
				writeRead(kAddress, kReadWhoAmI, m_whoAmI);
				state = kStateCheckId;
				break;
			}
			case kStateCheckId: {
				constexpr std::uint8_t kWhoAmIValue {0x70U};
				if (m_whoAmI[0U] != kWhoAmIValue) {
					return messages::SensorFault::WrongId;
				}
				// - CTRL6: 0, LPF1_G_BW = 000, FS_G = 0011 (+-1000 dps)
				constexpr std::uint8_t kCtrl6Value {0b0'000'0011U};
				// Write CTRL6: gyroscope full scale +-1000 dps.
				constexpr std::uint8_t kCtrl6Register {0x15U};
				static constexpr std::array<std::uint8_t, 2U> kWriteCtrl6 {kCtrl6Register, kCtrl6Value};
				write(kAddress, kWriteCtrl6);
				state = kStateWriteCtrl8;
				break;
			}
			case kStateWriteCtrl8: {
				// - CTRL8: HP_LPF2_XL_BW = 000, 0, XL_DUALC_EN = 0, 0, FS_XL = 01 (+-4 g)
				constexpr std::uint8_t kCtrl8Value {0b000'0'0'0'01U};
				// Write CTRL8: accelerometer full scale +-4 g.
				constexpr std::uint8_t kCtrl8Register {0x17U};
				static constexpr std::array<std::uint8_t, 2U> kWriteCtrl8 {kCtrl8Register, kCtrl8Value};
				write(kAddress, kWriteCtrl8);
				state = kStateWriteCtrl1To3;
				break;
			}
			case kStateWriteCtrl1To3: {
				// - CTRL1: 0, OP_MODE_XL = 000 (high performance), ODR_XL = 0101 (60 Hz)
				constexpr std::uint8_t kCtrl1Value {0b0'000'0101U};
				// - CTRL2: 0, OP_MODE_G = 000 (high performance), ODR_G = 0101 (60 Hz)
				constexpr std::uint8_t kCtrl2Value {0b0'000'0101U};
				// - CTRL3: BOOT = 0, BDU = 1 (bytes updated together), 000, IF_INC = 1 (address increments, reset
				//   value), 0, SW_RESET = 0
				constexpr std::uint8_t kCtrl3Value {0b0'1'000'1'0'0U};
				// Write CTRL1 .. CTRL3 in one transfer: 60 Hz. The data rates come last, so that measuring starts
				// with the right full scales.
				constexpr std::uint8_t kCtrl1Register {0x10U};
				static constexpr std::array<std::uint8_t, 4U> kWriteCtrl1To3 {kCtrl1Register, kCtrl1Value,
				                                                              kCtrl2Value, kCtrl3Value};
				write(kAddress, kWriteCtrl1To3);
				state = kStateIdle; // done once CTRL1 .. CTRL3 are written
				break;
			}
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}

	messages::SensorFault Lsm6dsv16xModule::handleRead(std::uint16_t& state,
	                                                   gnd::timer::Tick& /*delayMs*/) noexcept {
		constexpr std::uint16_t kStateReport {1U};

		switch (state) {
			case kStateIdle: {
				// Read OUTX_L_G .. OUTZ_H_A in one transfer: angular rate and acceleration.
				constexpr std::uint8_t kOutxLGRegister {0x22U};
				static constexpr std::array<std::uint8_t, 1U> kReadData {kOutxLGRegister};
				writeRead(kAddress, kReadData, m_data);
				state = kStateReport;
				break;
			}
			case kStateReport: {
				constexpr std::size_t kGyro {0U};          // first gyroscope byte in m_data
				constexpr std::size_t kAccelerometer {6U}; // first accelerometer byte in m_data
				constexpr std::int32_t kMdpsPerLsb {35};   // sensitivity at +-1000 dps (CTRL6): 35 mdps/LSB
				messages::MotionMeasured msg {};
				for (std::size_t axis {0U}; axis < 3U; ++axis) {
					std::size_t const offset {2U * axis};
					msg.angularRateMdps[axis] =
					    toRaw(m_data[kGyro + offset], m_data[kGyro + offset + 1U]) * kMdpsPerLsb;
					msg.accelerationMg[axis] =
					    toMg(toRaw(m_data[kAccelerometer + offset], m_data[kAccelerometer + offset + 1U]));
				}
				minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(msg);
				state = kStateIdle;
				break;
			}
			default:
				app_assert(false, AppAssertId::SensorHookMisuse);
				break;
		}
		return messages::SensorFault::None;
	}
} // namespace app
