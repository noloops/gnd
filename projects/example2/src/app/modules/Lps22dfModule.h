// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_LPS22DFMODULE_h
#define APP_MODULES_LPS22DFMODULE_h

#include <array>
#include <cstdint>

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/SensorModule.h"

namespace app {

	/// Pressure sensor LPS22DF on the X-NUCLEO-IKS4A1.
	/// - handleInit(): read WHO_AM_I, write CTRL_REG1 .. CTRL_REG3 (25 Hz) in one transfer
	/// - handleRead(): read pressure and temperature in one transfer, report PressureMeasured
	class Lps22dfModule final : public SensorModule {
	public:
		static constexpr std::uint16_t kDefaultIntervalMs {1000U};

		Lps22dfModule(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept;

	private:
		messages::SensorFault handleInit(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;
		messages::SensorFault handleRead(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;

		// Receive buffers: written by the bus until the next call of the hook.
		std::array<std::uint8_t, 1U> m_whoAmI {};
		std::array<std::uint8_t, 5U> m_data {}; // PRESS_OUT_XL, _L, _H, TEMP_OUT_L, _H
	};
} // namespace app

#endif // APP_MODULES_LPS22DFMODULE_h
