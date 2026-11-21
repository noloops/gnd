// Must not compile: signed value for a field.
#include "TestRegisters.h"
#include "ral/Bits.h"

constexpr auto b = ral::Bits<test::Ctl> {}.set<test::Ctl::MODE>(3);
