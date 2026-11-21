// Must not compile: at<T>(index) of a field that is no field array.
#include "TestRegisters.h"
#include "ral/Bits.h"

constexpr ral::Bits<test::Ctl> b = ral::Bits<test::Ctl> {}.at<test::Ctl::A>(0U).set();
