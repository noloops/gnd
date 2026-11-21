// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONTROLLER_h
#define CONTROLLER_h

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "gnd/Status.h"
#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"
#include "gnd/timer/Timer.h"

#include "Messages.h"
#include "ModuleBase.h"

/// Receiver by convention: no interface, one handleMsg overload per message type,
/// handleSignal() for signals, and handleTimeout() for timers.
class Controller final : private ModuleBase {
public:
	explicit Controller(gnd::timer::TimeoutManager& timeoutManager) noexcept
	    : ModuleBase {config::ModuleId::Controller, timeoutManager} {}

	void handleMsg(messages::TemperatureMeasured const& msg) {
		gnd::Status status {};
		updateTemperature(status, msg);
		config::ErrorId const error {status.ackError()};
		if (error == config::ErrorId::None) {
			std::printf("Controller: sensor %u = %d centi-degrees\n", static_cast<unsigned>(msg.sensorIndex),
			            static_cast<int>(msg.centiDegrees));
		} else {
			std::printf("Controller: temperature rejected, error %lu\n", static_cast<unsigned long>(error));
		}
	}

	void handleMsg(messages::ButtonPressed const& msg) {
		std::printf("Controller: button %u pressed\n", static_cast<unsigned>(msg.buttonIndex));
	}

	void handleSignal(config::SignalId const signal) {
		switch (signal) {
			case config::SignalId::Heartbeat: {
				std::printf("Controller: heartbeat, keep-alive timer (re)started\n");
				constexpr gnd::timer::Tick kKeepAliveTimeout {500U};
				startTimer(m_keepAliveTimer, kKeepAliveTimeout);
				break;
			}
			case config::SignalId::StartMeasurement: {
				std::printf("Controller: start measurement\n");
				constexpr gnd::timer::Tick kMeasurementTimeout {100U};
				startTimer(m_measurementTimer, kMeasurementTimeout);
				break;
			}
			default:
				std::printf("Controller: unknown signal %u\n", static_cast<unsigned>(signal));
				break;
		}
	}

	void handleTimeout(gnd::timer::TimerId const timerId) {
		unsigned long const now {static_cast<unsigned long>(gnd::timer::getTick())};
		switch (timerId) {
			case KeepAliveTimer::kId:
				std::printf("Controller: keep-alive timeout at %lu ms\n", now);
				break;
			case MeasurementTimer::kId:
				std::printf("Controller: measurement timeout at %lu ms\n", now);
				break;
			default:
				break;
		}
	}

private:
	// All timers of the module in one place; the IDs are only unique together with the ModuleId.
	using KeepAliveTimer = gnd::timer::Timer<1U>;
	using MeasurementTimer = gnd::timer::Timer<2U>;

	static constexpr std::size_t kSensorCount {2U};

	// Cascade pattern: every function starts with the guard, and checking is deferred to the caller.
	void updateTemperature(gnd::Status& status, messages::TemperatureMeasured const& msg) {
		if (status.hasError()) {
			return;
		}
		checkSensorIndex(status, msg.sensorIndex);
		checkRange(status, msg.centiDegrees);
		if (status.hasError()) {
			return;
		}
		m_temperatures[msg.sensorIndex] = msg.centiDegrees;
	}

	static void checkSensorIndex(gnd::Status& status, std::uint8_t const sensorIndex) {
		if (status.hasError()) {
			return;
		}
		if (sensorIndex >= kSensorCount) {
			status.setError(config::ErrorId::SensorIndexInvalid);
		}
	}

	static void checkRange(gnd::Status& status, std::int16_t const centiDegrees) {
		if (status.hasError()) {
			return;
		}
		constexpr std::int16_t kMinCentiDegrees {-4000};
		constexpr std::int16_t kMaxCentiDegrees {12500};
		if ((centiDegrees < kMinCentiDegrees) || (centiDegrees > kMaxCentiDegrees)) {
			status.setError(config::ErrorId::TemperatureOutOfRange);
		}
	}

	std::array<std::int16_t, kSensorCount> m_temperatures {};
	KeepAliveTimer m_keepAliveTimer {};
	MeasurementTimer m_measurementTimer {};
};

#endif // CONTROLLER_h
