// Must not compile: hi and lo swapped.
#include "ral/Field.h"

#include <cstdint>

enum class Bad : std::uint32_t {
	STOP = ral::bits<12U, 13U>(),
};
