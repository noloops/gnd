#ifndef TESTS_SUPPORT_TICKMOCK_h
#define TESTS_SUPPORT_TICKMOCK_h

#include "gnd/timer/Tick.h"

namespace testsupport {
	/// Controls the tick of the test implementation of gnd::timer::getTick() (TickMock.cpp).
	void setTick(gnd::timer::Tick tick) noexcept;
	void advanceTick(gnd::timer::Tick ticks) noexcept;
} // namespace testsupport

#endif // TESTS_SUPPORT_TICKMOCK_h
