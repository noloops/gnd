// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_LSM6DSV16XMODULE_h
#define APP_MODULES_LSM6DSV16XMODULE_h

#include <array>
#include <cstdint>

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/SensorModule.h"

namespace app {

	/// Motion sensor LSM6DSV16X (accelerometer and gyroscope) on the X-NUCLEO-IKS4A1.
	/// - handleInit(): read WHO_AM_I, write the full scales (CTRL6, CTRL8), then the data rates with BDU (CTRL1 .. CTRL3)
	/// - handleRead(): read angular rate and acceleration in one transfer (12 bytes), report MotionMeasured
	class Lsm6dsv16xModule final : public SensorModule {
	public:
		static constexpr std::uint16_t kDefaultIntervalMs {500U};

		Lsm6dsv16xModule(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept;

	private:
		messages::SensorFault handleInit(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;
		messages::SensorFault handleRead(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;

		// Receive buffers: written by the bus until the next call of the hook.
		std::array<std::uint8_t, 1U> m_whoAmI {};
		std::array<std::uint8_t, 12U> m_data {}; // OUTX_L_G .. OUTZ_H_G, OUTX_L_A .. OUTZ_H_A
	};
} // namespace app

#endif // APP_MODULES_LSM6DSV16XMODULE_h
