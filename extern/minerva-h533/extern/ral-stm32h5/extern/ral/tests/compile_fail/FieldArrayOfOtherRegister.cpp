// Must not compile: a field array of another register.
#include "TestRegisters.h"
#include "ral/Bits.h"

ral::Bits<test::Mode> f(std::uint32_t const pin) noexcept { return ral::Bits<test::Mode> {}.at<test::Set::BS_0_3>(pin).set(); }
