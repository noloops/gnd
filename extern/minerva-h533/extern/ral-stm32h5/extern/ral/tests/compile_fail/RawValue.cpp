// Must not compile: a Bits from a raw number.
#include "TestRegisters.h"
#include "ral/Bits.h"

auto const b = ral::Bits<test::Ctl> {5U};
