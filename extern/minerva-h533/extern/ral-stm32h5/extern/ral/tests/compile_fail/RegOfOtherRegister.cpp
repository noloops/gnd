// Must not compile: the value of another register assigned to a register.
#include "TestRegisters.h"
#include "ral/Bits.h"

void f(volatile ral::Reg<test::Ctl>* const p) {
	*p = ral::Bits<test::Other> {}.reg();
}
