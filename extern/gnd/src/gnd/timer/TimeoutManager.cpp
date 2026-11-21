// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "gnd/timer/TimeoutManager.h"

#include "gnd/GndAsserts.h"

namespace gnd::timer {

	// All time comparisons are overflow-safe (modulo 2^32): "a is not after b" <=> (b - a) <= kMaxDuration.

	void TimeoutManager::start(config::ModuleId const receiver, TimerBase& timer, Tick const duration) noexcept {
		gnd_assert(duration <= kMaxDuration, GndAssertId::TimerDurationTooLong);
		if (timer.m_running) {
			unlink(timer);
		}

		timer.m_receiver = receiver;
		timer.m_expiry = getTick() + duration; // modulo 2^32
		timer.m_running = true;

		// Insert behind all timers with the same or earlier deadline (FIFO for identical deadlines).
		if ((m_pHead == nullptr) || ((timer.m_expiry - m_pHead->m_expiry) > kMaxDuration)) {
			timer.m_pNext = m_pHead;
			m_pHead = &timer;
		} else {
			TimerBase* pNode {m_pHead};
			while ((pNode->m_pNext != nullptr) && ((timer.m_expiry - pNode->m_pNext->m_expiry) <= kMaxDuration)) {
				pNode = pNode->m_pNext;
			}
			timer.m_pNext = pNode->m_pNext;
			pNode->m_pNext = &timer;
		}
	}

	void TimeoutManager::stop(TimerBase& timer) noexcept {
		if (timer.m_running) {
			unlink(timer);
		}
	}

	bool TimeoutManager::nextTimeout(Tick const now, TimeoutElement& element) noexcept {
		// The list is sorted by deadline: if the first timer has not expired, none has.
		bool const expired {(m_pHead != nullptr) && ((now - m_pHead->m_expiry) <= kMaxDuration)};
		if (expired) {
			TimerBase& timer {*m_pHead};
			m_pHead = timer.m_pNext;
			timer.m_pNext = nullptr;
			timer.m_running = false;
			element.receiver = timer.m_receiver;
			element.timerId = timer.m_timerId;
		}
		return expired;
	}

	void TimeoutManager::unlink(TimerBase& timer) noexcept {
		if (m_pHead == &timer) {
			m_pHead = timer.m_pNext;
		} else {
			TimerBase* pNode {m_pHead};
			while ((pNode != nullptr) && (pNode->m_pNext != &timer)) {
				pNode = pNode->m_pNext;
			}
			// A running timer that is not linked into this list belongs to a different TimeoutManager.
			gnd_assert(pNode != nullptr, GndAssertId::TimerNotOwned);
			pNode->m_pNext = timer.m_pNext;
		}
		timer.m_pNext = nullptr;
		timer.m_running = false;
	}
} // namespace gnd::timer
