// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>
#include <type_traits>

#include <gtest/gtest.h>

#include "gnd/Status.h"

#include "support/AssertPattern.h"

namespace {
	using gnd::Status;
	using testsupport::statusAssertPattern;

	static_assert(!std::is_copy_constructible_v<Status>, "Status must not be copyable");
	static_assert(!std::is_copy_assignable_v<Status>, "Status must not be copyable");
	static_assert(!std::is_move_constructible_v<Status>, "Status must not be movable");
	static_assert(!std::is_move_assignable_v<Status>, "Status must not be movable");

	// Functions following the cascade pattern
	void level3(Status& status, std::uint32_t& value, bool const fail) {
		if (status.hasError()) {
			return;
		}
		if (fail) {
			status.setError(config::ErrorId::TestErrorA);
			return;
		}
		value = 3U;
	}

	void level2(Status& status, std::uint32_t& value, bool const fail) {
		if (status.hasError()) {
			return;
		}
		level3(status, value, fail);
		if (status.hasError()) {
			return;
		}
		value += 20U;
	}

	void level1(Status& status, std::uint32_t& value, std::uint32_t& calls, bool const fail) {
		if (status.hasError()) {
			return;
		}
		level2(status, value, fail);
		++calls;
		level2(status, value, false); // does nothing after an error
		++calls;
	}

	TEST(StatusTest, NewStatusHasNoError) {
		Status status {};
		EXPECT_FALSE(status.hasError());
		EXPECT_EQ(status.ackError(), config::ErrorId::None);
	}

	TEST(StatusTest, SetErrorIsReported) {
		Status status {};
		status.setError(config::ErrorId::TestErrorA);
		EXPECT_TRUE(status.hasError());
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorA);
	}

	TEST(StatusTest, SetErrorNoneBecomesUnknown) {
		Status status {};
		status.setError(config::ErrorId::None);
		EXPECT_TRUE(status.hasError());
		EXPECT_EQ(status.ackError(), config::ErrorId::Unknown);
	}

	TEST(StatusTest, ClearErrorAllowsNewError) {
		Status status {};
		status.setError(config::ErrorId::TestErrorA);
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorA);
		status.clearError();
		EXPECT_FALSE(status.hasError());
		status.setError(config::ErrorId::TestErrorB);
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorB);
	}

	TEST(StatusTest, CascadeWithoutErrorRunsAllLevels) {
		Status status {};
		std::uint32_t value {0U};
		std::uint32_t calls {0U};
		level1(status, value, calls, false);
		EXPECT_EQ(status.ackError(), config::ErrorId::None);
		EXPECT_EQ(value, 23U);
		EXPECT_EQ(calls, 2U);
	}

	TEST(StatusTest, CascadeStopsAfterFirstError) {
		Status status {};
		std::uint32_t value {0U};
		std::uint32_t calls {0U};
		level1(status, value, calls, true);
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorA);
		EXPECT_EQ(value, 0U);
		EXPECT_EQ(calls, 2U); // level1 keeps running; the called functions return immediately
	}

	TEST(StatusTest, GuardKeepsStatusUnchanged) {
		Status status {};
		status.setError(config::ErrorId::TestErrorB);
		std::uint32_t value {7U};
		level3(status, value, true);
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorB);
		EXPECT_EQ(value, 7U);
	}

	TEST(StatusDeathTest, DestructorAssertsWhenNotChecked) {
		EXPECT_DEATH({ Status const status {}; }, statusAssertPattern(config::ErrorId::None));
	}

	TEST(StatusDeathTest, DestructorAssertsWhenErrorNotChecked) {
		EXPECT_DEATH(
		    {
			    Status status {};
			    status.setError(config::ErrorId::TestErrorA);
		    },
		    statusAssertPattern(config::ErrorId::TestErrorA));
	}

	TEST(StatusDeathTest, ClearErrorRequiresNewCheck) {
		EXPECT_DEATH(
		    {
			    Status status {};
			    status.setError(config::ErrorId::TestErrorA);
			    static_cast<void>(status.ackError());
			    status.clearError();
		    },
		    statusAssertPattern(config::ErrorId::None));
	}

	TEST(StatusTest, SecondErrorIsIgnored) {
		Status status {};
		status.setError(config::ErrorId::TestErrorA);
		status.setError(config::ErrorId::TestErrorB);
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorA);
	}

	TEST(StatusTest, SecondErrorAfterAckLeavesStatusUnchanged) {
		Status status {};
		status.setError(config::ErrorId::TestErrorA);
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorA);
		status.setError(config::ErrorId::TestErrorB); // remains checked, error A stays latched
		EXPECT_EQ(status.ackError(), config::ErrorId::TestErrorA);
	}
} // namespace
