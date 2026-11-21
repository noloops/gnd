// Must not compile: index 4 of an array of 4 fields, in a constant expression.
#include "TestRegisters.h"
#include "ral/Bits.h"

constexpr ral::Bits<test::Set> b = ral::Bits<test::Set> {}.at<test::Set::BS_0_3>(4U).set();
