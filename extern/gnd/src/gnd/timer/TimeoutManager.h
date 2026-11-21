// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_TIMER_TIMEOUTMANAGER_h
#define GND_TIMER_TIMEOUTMANAGER_h

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutElement.h"
#include "gnd/timer/Timer.h"

#include "config/ModuleId.h"

namespace gnd::timer {

	/// Manages the active timers of one priority context. Only the root of the list is stored;
	/// the timers themselves are the list nodes, sorted by their absolute deadline.
	///
	/// A TimeoutManager is used only from its own context and therefore does not need a lock.
	/// It is not a scheduler: the loop that calls nextTimeout() and distributes the timeouts to the modules
	/// lives in the application.
	class TimeoutManager final {
	public:
		TimeoutManager() noexcept = default;
		~TimeoutManager() = default;

		// Largest timer duration (2^31 - 1 ticks, about 24.8 days). Deadlines are compared modulo 2^32;
		// "a is not after b" means (b - a) <= kMaxDuration. For this to work, all compared
		// points in time must be at most kMaxDuration apart.
		static constexpr Tick kMaxDuration {0x7FFFFFFFU};

		/// Starts the timer for the receiver with the deadline getTick() + duration; a running timer is
		/// restarted. duration > kMaxDuration -> assert.
		void start(config::ModuleId receiver, TimerBase& timer, Tick duration) noexcept;

		/// Stops the timer; a timer that is not running remains unchanged.
		void stop(TimerBase& timer) noexcept;

		/// Removes the next timer whose deadline is not after now (for identical deadlines, in
		/// start order).
		///
		/// now is typically a getTick() value read once, which the application uses in a loop
		/// to collect all expired timers. A timer started by a handler in that loop has a deadline
		/// after now and will only be returned with a later now.
		/// Expired timers must be collected within kMaxDuration ticks.
		/// @return false if no timer has expired
		[[nodiscard]] bool nextTimeout(Tick now, TimeoutElement& element) noexcept;

		// Not copyable or movable.
		TimeoutManager(TimeoutManager const&)            = delete;
		TimeoutManager& operator=(TimeoutManager const&) = delete;
		TimeoutManager(TimeoutManager&&)                 = delete;
		TimeoutManager& operator=(TimeoutManager&&)      = delete;

	private:
		void unlink(TimerBase& timer) noexcept;

		TimerBase* m_pHead {nullptr};
	};
} // namespace gnd::timer

#endif // GND_TIMER_TIMEOUTMANAGER_h
