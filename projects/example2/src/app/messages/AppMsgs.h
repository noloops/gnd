// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MESSAGES_APPMSGS_h
#define APP_MESSAGES_APPMSGS_h

#include <array>
#include <cstdint>

#include "config/TypeIds.h"

namespace messages {

	/// Identifies the sending sensor of the X-NUCLEO-IKS4A1 in the MeasurementChanged and SensorFailed messages.
	enum class Sensor : std::uint8_t {
		Stts22h = 1U,
		Lps22df = 2U,
		Sht40 = 3U,
		Lsm6dsv16x = 4U
	};

	/// Switches the periodic measurement on or off. Switching on repeats the sensor configuration.
	/// ConsoleModule -> sensor module.
	struct SetMeasurementEnabled final {
		bool enabled;
	};

	/// New measurement interval; the sensor module limits it to its range. ConsoleModule -> sensor module.
	struct SetMeasurementInterval final {
		std::uint16_t intervalMs;
	};

	/// The measurement settings have changed (also reported after start). Sensor module -> ConsoleModule.
	struct MeasurementChanged final {
		Sensor sensor;
		bool enabled;
		std::uint16_t intervalMs;
	};

	/// New temperature. Stts22hModule -> ConsoleModule.
	struct TemperatureMeasured final {
		std::int16_t centiCelsius; // 1/100 degree Celsius
	};

	/// New pressure and temperature, from the same measurement. Lps22dfModule -> ConsoleModule.
	struct PressureMeasured final {
		std::int32_t pressurePa;   // Pa = 1/100 hPa
		std::int16_t centiCelsius; // 1/100 degree Celsius
	};

	/// New temperature and relative humidity, from the same measurement. Sht40Module -> ConsoleModule.
	struct HumidityMeasured final {
		std::int16_t centiCelsius;  // 1/100 degree Celsius
		std::uint16_t centiPercent; // relative humidity in 1/100 %, 0 .. 10000
	};

	/// New acceleration and angular rate (X, Y, Z), from the same measurement. Lsm6dsv16xModule -> ConsoleModule.
	struct MotionMeasured final {
		std::array<std::int16_t, 3U> accelerationMg;   // mg (1/1000 of standard gravity)
		std::array<std::int32_t, 3U> angularRateMdps; // mdps (1/1000 degree per second)
	};

	/// Why a sensor access failed.
	enum class SensorFault : std::uint8_t {
		None = 0U,    // no error (return value of the SensorModule hooks; never in SensorFailed)
		Nack = 1U,    // the sensor does not answer
		BusError = 2U,
		WrongId = 3U, // a different chip answers at the address
		Crc = 4U      // the checksum of the received data is wrong
	};

	/// A sensor access failed; the sensor is configured again before the next measurement.
	/// Sensor module -> ConsoleModule.
	struct SensorFailed final {
		Sensor sensor;
		SensorFault fault;
	};
} // namespace messages

#endif // APP_MESSAGES_APPMSGS_h
