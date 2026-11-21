// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <array>
#include <cstdint>
#include <type_traits>

#include <gtest/gtest.h>

#include "gnd/timer/TimeoutManager.h"
#include "gnd/timer/Timer.h"

#include "support/AssertPattern.h"
#include "support/TickMock.h"

namespace {
	using gnd::timer::Tick;
	using gnd::timer::TimeoutElement;
	using gnd::timer::TimeoutManager;
	using gnd::timer::TimerBase;
	using gnd::timer::TimerId;

	// This is how a module declares its timers: all IDs in one place.
	using KeepAliveTimer = gnd::timer::Timer<1U>;
	using RetryTimer = gnd::timer::Timer<2U>;
	using PollTimer = gnd::timer::Timer<3U>;

	static_assert(KeepAliveTimer::kId == TimerId {1U}, "id is a compile-time constant");
	static_assert(std::is_enum_v<TimerId>, "TimerId is an opaque enum");

	constexpr TimerId kNoTimeout {}; // timer IDs start at 1
	static_assert(!std::is_copy_constructible_v<KeepAliveTimer>, "timers must not be copyable");
	static_assert(!std::is_copy_constructible_v<TimeoutManager>, "TimeoutManager must not be copyable");

	/// Next timeout as TimerId; kNoTimeout = none.
	TimerId next(TimeoutManager& manager) {
		TimeoutElement element {};
		TimerId id {kNoTimeout};
		if (manager.nextTimeout(gnd::timer::getTick(), element)) {
			id = element.timerId;
		}
		return id;
	}

	class TimeoutManagerTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testsupport::setTick(1000U);
		}
	};

	TEST_F(TimeoutManagerTest, EmptyManagerHasNoTimeout) {
		TimeoutManager manager {};
		EXPECT_EQ(next(manager), kNoTimeout);
	}

	TEST_F(TimeoutManagerTest, ExpiresExactlyAfterDuration) {
		TimeoutManager manager {};
		KeepAliveTimer timer {};
		manager.start(config::ModuleId::ModuleB, timer, 100U);
		EXPECT_TRUE(timer.isRunning());

		testsupport::advanceTick(99U);
		EXPECT_EQ(next(manager), kNoTimeout);

		testsupport::advanceTick(1U);
		TimeoutElement element {};
		ASSERT_TRUE(manager.nextTimeout(gnd::timer::getTick(), element));
		EXPECT_EQ(element.receiver, config::ModuleId::ModuleB);
		EXPECT_EQ(element.timerId, KeepAliveTimer::kId);
		EXPECT_FALSE(timer.isRunning());
		EXPECT_EQ(next(manager), kNoTimeout);
	}

	TEST_F(TimeoutManagerTest, ZeroDurationExpiresImmediately) {
		TimeoutManager manager {};
		KeepAliveTimer timer {};
		manager.start(config::ModuleId::ModuleA, timer, 0U);
		EXPECT_EQ(next(manager), KeepAliveTimer::kId);
	}

	TEST_F(TimeoutManagerTest, TimeoutsInOrderOfExpiry) {
		TimeoutManager manager {};
		KeepAliveTimer keepAlive {};
		RetryTimer retry {};
		PollTimer poll {};
		manager.start(config::ModuleId::ModuleA, keepAlive, 300U);
		manager.start(config::ModuleId::ModuleA, retry, 100U);
		manager.start(config::ModuleId::ModuleA, poll, 200U);

		testsupport::advanceTick(1000U); // all expired, order by deadline
		EXPECT_EQ(next(manager), RetryTimer::kId);
		EXPECT_EQ(next(manager), PollTimer::kId);
		EXPECT_EQ(next(manager), KeepAliveTimer::kId);
		EXPECT_EQ(next(manager), kNoTimeout);
	}

	TEST_F(TimeoutManagerTest, EqualExpiryInStartOrder) {
		TimeoutManager manager {};
		KeepAliveTimer keepAlive {};
		RetryTimer retry {};
		manager.start(config::ModuleId::ModuleA, keepAlive, 50U);
		manager.start(config::ModuleId::ModuleA, retry, 50U);
		testsupport::advanceTick(50U);
		EXPECT_EQ(next(manager), KeepAliveTimer::kId);
		EXPECT_EQ(next(manager), RetryTimer::kId);
	}

	TEST_F(TimeoutManagerTest, StartedAtDifferentTimes) {
		TimeoutManager manager {};
		KeepAliveTimer keepAlive {};
		RetryTimer retry {};
		manager.start(config::ModuleId::ModuleA, keepAlive, 100U); // expires at 1100
		testsupport::advanceTick(60U);
		manager.start(config::ModuleId::ModuleA, retry, 50U); // expires at 1110
		testsupport::advanceTick(40U);
		EXPECT_EQ(next(manager), KeepAliveTimer::kId);
		EXPECT_EQ(next(manager), kNoTimeout);
		testsupport::advanceTick(10U);
		EXPECT_EQ(next(manager), RetryTimer::kId);
	}

	TEST_F(TimeoutManagerTest, RestartReplacesRunningTimer) {
		TimeoutManager manager {};
		KeepAliveTimer timer {};
		manager.start(config::ModuleId::ModuleA, timer, 100U);
		testsupport::advanceTick(80U);
		manager.start(config::ModuleId::ModuleB, timer, 100U); // restarted from now, new receiver
		testsupport::advanceTick(80U);
		EXPECT_EQ(next(manager), kNoTimeout);
		testsupport::advanceTick(20U);
		TimeoutElement element {};
		ASSERT_TRUE(manager.nextTimeout(gnd::timer::getTick(), element));
		EXPECT_EQ(element.receiver, config::ModuleId::ModuleB);
		EXPECT_EQ(next(manager), kNoTimeout); // only one timeout
	}

	TEST_F(TimeoutManagerTest, StopRemovesTimer) {
		TimeoutManager manager {};
		KeepAliveTimer keepAlive {};
		RetryTimer retry {};
		PollTimer poll {};
		manager.start(config::ModuleId::ModuleA, keepAlive, 10U);
		manager.start(config::ModuleId::ModuleA, retry, 20U);
		manager.start(config::ModuleId::ModuleA, poll, 30U);

		manager.stop(retry); // from the middle
		EXPECT_FALSE(retry.isRunning());
		manager.stop(keepAlive); // at the head
		manager.stop(retry);     // not running: no effect

		testsupport::advanceTick(100U);
		EXPECT_EQ(next(manager), PollTimer::kId);
		EXPECT_EQ(next(manager), kNoTimeout);
	}

	TEST_F(TimeoutManagerTest, StoppedTimerCanBeRestarted) {
		TimeoutManager manager {};
		KeepAliveTimer timer {};
		manager.start(config::ModuleId::ModuleA, timer, 10U);
		manager.stop(timer);
		manager.start(config::ModuleId::ModuleA, timer, 20U);
		testsupport::advanceTick(20U);
		EXPECT_EQ(next(manager), KeepAliveTimer::kId);
	}

	TEST_F(TimeoutManagerTest, WorksAcrossTickOverflow) {
		TimeoutManager manager {};
		testsupport::setTick(0xFFFFFFF0U);
		KeepAliveTimer keepAlive {};
		RetryTimer retry {};
		manager.start(config::ModuleId::ModuleA, keepAlive, 0x20U); // expires at 0x00000010
		manager.start(config::ModuleId::ModuleA, retry, 0x08U);     // expires at 0xFFFFFFF8

		testsupport::setTick(0xFFFFFFF8U);
		EXPECT_EQ(next(manager), RetryTimer::kId);
		testsupport::setTick(0xFFFFFFFFU);
		EXPECT_EQ(next(manager), kNoTimeout);
		testsupport::setTick(0x0000000FU);
		EXPECT_EQ(next(manager), kNoTimeout);
		testsupport::setTick(0x00000010U);
		EXPECT_EQ(next(manager), KeepAliveTimer::kId);
	}

	TEST_F(TimeoutManagerTest, TimerStartedInHandlerDoesNotExpireEarly) {
		TimeoutManager manager {};
		KeepAliveTimer keepAlive {};
		RetryTimer retry {};
		manager.start(config::ModuleId::ModuleA, keepAlive, 10U);
		testsupport::advanceTick(10U);

		// Runtime: read getTick() once, then collect all expired timers using that value
		Tick const now {gnd::timer::getTick()};
		TimeoutElement element {};
		std::uint32_t handled {0U};
		while (manager.nextTimeout(now, element)) {
			// "Handler": time passes, then a new timer is started (its start is after now)
			++handled;
			testsupport::advanceTick(5U);
			manager.start(config::ModuleId::ModuleA, retry, 3U);
		}
		EXPECT_EQ(handled, 1U);
		EXPECT_TRUE(retry.isRunning());

		// Started at now + 5, expires at now + 8
		EXPECT_FALSE(manager.nextTimeout(now + 7U, element));
		EXPECT_TRUE(manager.nextTimeout(now + 8U, element));
		EXPECT_EQ(element.timerId, RetryTimer::kId);
	}

	TEST_F(TimeoutManagerTest, ZeroDurationRestartInHandlerComesInNextRound) {
		TimeoutManager manager {};
		KeepAliveTimer timer {};
		manager.start(config::ModuleId::ModuleA, timer, 0U);
		testsupport::advanceTick(1U);

		Tick const now {gnd::timer::getTick()};
		TimeoutElement element {};
		std::uint32_t handled {0U};
		while (manager.nextTimeout(now, element)) {
			++handled;
			testsupport::advanceTick(1U);
			manager.start(config::ModuleId::ModuleA, timer, 0U); // no infinite loop: start is after now
		}
		EXPECT_EQ(handled, 1U);
		EXPECT_EQ(next(manager), KeepAliveTimer::kId); // with a new now
	}

	TEST_F(TimeoutManagerTest, MaxDurationExpires) {
		TimeoutManager manager {};
		KeepAliveTimer timer {};
		manager.start(config::ModuleId::ModuleA, timer, TimeoutManager::kMaxDuration);
		Tick const start {gnd::timer::getTick()};
		TimeoutElement element {};
		EXPECT_FALSE(manager.nextTimeout(start + TimeoutManager::kMaxDuration - 1U, element));
		EXPECT_TRUE(manager.nextTimeout(start + TimeoutManager::kMaxDuration, element));
	}

	// Pseudo-random sequence of start/stop/time advancement against a reference model with 64-bit time,
	// starting shortly before the 32-bit tick overflows.
	TEST_F(TimeoutManagerTest, RandomSequenceMatchesReference) {
		TimeoutManager manager {};
		testsupport::setTick(0xFFFF0000U);
		std::uint64_t now {0xFFFF0000U};

		struct Reference final {
			bool running;
			std::uint64_t expiry;
			std::uint64_t sequence; // start order for identical deadlines
		};

		gnd::timer::Timer<1U> t1 {};
		gnd::timer::Timer<2U> t2 {};
		gnd::timer::Timer<3U> t3 {};
		gnd::timer::Timer<4U> t4 {};
		gnd::timer::Timer<5U> t5 {};
		gnd::timer::Timer<6U> t6 {};
		std::array<TimerBase*, 6U> const timers {{&t1, &t2, &t3, &t4, &t5, &t6}};
		std::array<Reference, 6U> reference {};

		std::uint32_t random {2024U};
		auto nextRandom = [&random]() {
			random = (random * 1103515245U) + 12345U;
			return (random >> 16U) & 0x7FFFU;
		};

		std::uint64_t sequence {0U};
		std::uint32_t timeouts {0U};
		for (std::uint32_t step {0U}; step < 20000U; ++step) {
			std::uint32_t const action {nextRandom() % 4U};
			std::size_t const index {nextRandom() % timers.size()};
			if (action == 0U) {
				Tick const duration {nextRandom() % 200U};
				manager.start(config::ModuleId::ModuleA, *timers[index], duration);
				reference[index] = Reference {true, now + duration, ++sequence};
			} else if (action == 1U) {
				manager.stop(*timers[index]);
				reference[index].running = false;
			} else {
				Tick const delta {nextRandom() % 50U};
				testsupport::advanceTick(delta);
				now += delta;

				TimeoutElement element {};
				while (manager.nextTimeout(gnd::timer::getTick(), element)) {
					// Expected: expired timer with the earliest deadline; for ties, the one started first
					std::size_t expected {timers.size()};
					for (std::size_t i {0U}; i < timers.size(); ++i) {
						bool const due {reference[i].running && (reference[i].expiry <= now)};
						bool const earlier {(expected == timers.size()) ||
						                    (reference[i].expiry < reference[expected].expiry) ||
						                    ((reference[i].expiry == reference[expected].expiry) &&
						                     (reference[i].sequence < reference[expected].sequence))};
						if (due && earlier) {
							expected = i;
						}
					}
					ASSERT_LT(expected, timers.size()) << "step " << step;
					ASSERT_EQ(element.timerId, timers[expected]->timerId()) << "step " << step;
					reference[expected].running = false;
					++timeouts;
				}
				for (std::size_t i {0U}; i < timers.size(); ++i) {
					bool const stillDue {reference[i].running && (reference[i].expiry <= now)};
					ASSERT_FALSE(stillDue) << "step " << step << " timer " << i;
				}
			}
			for (std::size_t i {0U}; i < timers.size(); ++i) {
				ASSERT_EQ(timers[i]->isRunning(), reference[i].running) << "step " << step << " timer " << i;
			}
		}
		EXPECT_GT(timeouts, 1000U);
		EXPECT_GT(now, 0x100000000U); // the 32-bit tick has overflowed
	}

	TEST(TimeoutManagerDeathTest, StoppingTimerOfOtherManagerAsserts) {
		testsupport::setTick(0U);
		TimeoutManager first {};
		TimeoutManager second {};
		KeepAliveTimer keepAlive {};
		RetryTimer retry {};
		first.start(config::ModuleId::ModuleA, keepAlive, 10U);
		first.start(config::ModuleId::ModuleA, retry, 20U);
		EXPECT_DEATH(second.stop(retry), testsupport::assertPattern(gnd::GndAssertId::TimerNotOwned));
		// In the parent process the timers are still running; stop them before the scope ends so ~TimerBase() does not assert.
		first.stop(keepAlive);
		first.stop(retry);
	}

	TEST(TimeoutManagerDeathTest, DurationAboveMaximumAsserts) {
		TimeoutManager manager {};
		KeepAliveTimer timer {};
		EXPECT_DEATH(manager.start(config::ModuleId::ModuleA, timer, TimeoutManager::kMaxDuration + 1U),
		             testsupport::assertPattern(gnd::GndAssertId::TimerDurationTooLong));
	}

	TEST(TimeoutManagerDeathTest, DestroyRunningTimerAsserts) {
		TimeoutManager manager {};
		EXPECT_DEATH(
		    {
			    KeepAliveTimer timer {};
			    manager.start(config::ModuleId::ModuleA, timer, 100U);
			    // timer's destructor triggers the assert
		    },
		    testsupport::assertPattern(gnd::GndAssertId::TimerDestroyedWhileRunning));
	}
} // namespace
