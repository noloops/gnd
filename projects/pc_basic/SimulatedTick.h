#ifndef SIMULATEDTICK_h
#define SIMULATEDTICK_h

#include "gnd/timer/Tick.h"

namespace simulation {
	/// On the PC there is no SysTick interrupt; time is simulated in the main loop.
	void advanceTick(gnd::timer::Tick ticks) noexcept;
} // namespace simulation

#endif // SIMULATEDTICK_h
