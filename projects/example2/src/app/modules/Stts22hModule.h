// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_STTS22HMODULE_h
#define APP_MODULES_STTS22HMODULE_h

#include <array>
#include <cstdint>

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/SensorModule.h"

namespace app {

	/// Temperature sensor STTS22H on the X-NUCLEO-IKS4A1.
	/// - handleInit(): read WHOAMI, write CTRL (free-running at 25 Hz)
	/// - handleRead(): read TEMP_L_OUT and TEMP_H_OUT, report TemperatureMeasured
	class Stts22hModule final : public SensorModule {
	public:
		static constexpr std::uint16_t kDefaultIntervalMs {500U};

		Stts22hModule(gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept;

	private:
		messages::SensorFault handleInit(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;
		messages::SensorFault handleRead(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept final;

		// Receive buffers: written by the bus until the next call of the hook.
		std::array<std::uint8_t, 1U> m_whoAmI {};
		std::array<std::uint8_t, 2U> m_temperature {}; // TEMP_L_OUT, TEMP_H_OUT
	};
} // namespace app

#endif // APP_MODULES_STTS22HMODULE_h
