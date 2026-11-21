// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_SHT40MODULE_h
#define APP_MODULES_SHT40MODULE_h

#include <array>
#include <cstdint>

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/SensorModule.h"

namespace app {

	/// Humidity sensor SHT40 on the X-NUCLEO-IKS4A1. It has no registers but commands: write a command, wait until
	/// the sensor has the answer (kCommandTimeMs, the bus is released meanwhile), read 6 bytes (two 16-bit values,
	/// each followed by a CRC-8).
	/// - handleInit(): read the serial number and check its CRC (the SHT40 has no WHOAMI)
	/// - handleRead(): measure with high repeatability, check the CRC, report HumidityMeasured
	class Sht40Module final : public SensorModule {
	public:
		static constexpr std::uint16_t kDefaultIntervalMs {1000U};

		// Time between command and answer (datasheet: at most 8.3 ms for a measurement with high repeatability).
		static constexpr gnd::timer::Tick kCommandTimeMs {10U};

		Sht40Module(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept;

	private:
		messages::SensorFault handleInit(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;
		messages::SensorFault handleRead(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;

		// Receive buffer, written by the bus until the next call of the hook: value 1 (MSB, LSB, CRC),
		// value 2 (MSB, LSB, CRC).
		std::array<std::uint8_t, 6U> m_answer {};
	};
} // namespace app

#endif // APP_MODULES_SHT40MODULE_h
