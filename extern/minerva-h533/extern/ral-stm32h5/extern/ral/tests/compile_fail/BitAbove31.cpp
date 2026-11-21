// Must not compile: a bit position above 31.
#include "ral/Field.h"

#include <cstdint>

enum class Bad : std::uint32_t {
	X = ral::bit<32U>(),
};
