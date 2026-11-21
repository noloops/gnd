#ifndef GND_TIMER_TIMEOUTELEMENT_h
#define GND_TIMER_TIMEOUTELEMENT_h

#include "gnd/timer/Timer.h"

#include "config/ModuleId.h"

namespace gnd::timer {

	/// An expired timer: receiver and TimerId.
	struct TimeoutElement final {
		config::ModuleId receiver {};
		TimerId timerId {};
	};
} // namespace gnd::timer

#endif // GND_TIMER_TIMEOUTELEMENT_h
