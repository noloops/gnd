#ifndef MESSAGES_h
#define MESSAGES_h

#include <cstdint>

#include "config/TypeIds.h"

namespace messages {
	struct TemperatureMeasured final {
		std::int16_t centiDegrees;
		std::uint8_t sensorIndex;
	};

	struct ButtonPressed final {
		std::uint8_t buttonIndex;
	};
} // namespace messages

#endif // MESSAGES_h
