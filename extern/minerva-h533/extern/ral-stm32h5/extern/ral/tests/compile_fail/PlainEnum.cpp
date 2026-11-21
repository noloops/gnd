// Must not compile: a plain enum as register type.
#include "ral/Reg.h"

#include <cstdint>

enum Plain : std::uint32_t { A };
ral::Reg<Plain> r {};
