// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_TIMER_TIMER_h
#define GND_TIMER_TIMER_h

#include <cstdint>

#include "gnd/GndAsserts.h"
#include "gnd/timer/Tick.h"

#include "config/ModuleId.h"

namespace gnd::timer {

	/// Identifier of a timer; only unique together with the receiver's ModuleId.
	/// Opaque enum (like TypeId): values are assigned via Timer<N>, there are no enumerators.
	enum class TimerId : std::uint16_t {
	};

	class TimeoutManager;

	/// Base of all timers and at the same time an element of the list of active timers in a TimeoutManager.
	/// Storage lives in the module, so the number of timers is not limited.
	///
	/// A running timer must not be destroyed (it is still linked into the list).
	class TimerBase {
	public:
		[[nodiscard]] TimerId timerId() const noexcept {
			return m_timerId;
		}

		[[nodiscard]] bool isRunning() const noexcept {
			return m_running;
		}

		// Not copyable or movable.
		TimerBase(TimerBase const&)            = delete;
		TimerBase& operator=(TimerBase const&) = delete;
		TimerBase(TimerBase&&)                 = delete;
		TimerBase& operator=(TimerBase&&)      = delete;

	protected:
		explicit TimerBase(TimerId const id) noexcept : m_timerId {id} {}

		/// A running timer must not be destroyed because it is linked into the TimeoutManager's
		/// list. A stop signal (stop()) must be issued before destroying the object.
		~TimerBase() noexcept {
			gnd_assert(!m_running, GndAssertId::TimerDestroyedWhileRunning);
		}

	private:
		friend class TimeoutManager;

		TimerId const m_timerId;
		config::ModuleId m_receiver {}; // set by TimeoutManager::start()
		Tick m_expiry {0U};             // absolute expiration deadline (modulo 2^32)
		TimerBase* m_pNext {nullptr};
		bool m_running {false};
	};

	/// Timer with a fixed ID. In the module header, all timers of a module are declared in one place:
	///
	///     using KeepAliveTimer = gnd::timer::Timer<1U>;
	///     using RetryTimer = gnd::timer::Timer<2U>;
	///     KeepAliveTimer m_keepAliveTimer {};
	///
	/// and distinguished in the handler via switch:  case KeepAliveTimer::kId:
	template <std::uint16_t TId>
	class Timer final : public TimerBase {
		// 0 is reserved: TimerId {} is the default value (e.g. in TimeoutElement) and means "no timer".
		static_assert(TId != 0U, "timer id 0 is reserved");

	public:
		static constexpr TimerId kId {TId};

		Timer() noexcept : TimerBase {kId} {}
	};
} // namespace gnd::timer

#endif // GND_TIMER_TIMER_h
