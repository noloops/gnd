// Must not compile: a field array without at<T>(index).
#include "TestRegisters.h"
#include "ral/Bits.h"

constexpr ral::Bits<test::Set> b = ral::Bits<test::Set>::create<test::Set::BS_0_3>();
