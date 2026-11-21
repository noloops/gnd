// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of testsupport::MockRegistry and at the same time the pattern of docs/psal-mocking.md, with a tiny stand-in
// for a PSAL: a drive (strict mock) and a trace output (nice mock). In a product, driveMove() and trace() would be
// the test implementations of private PSAL methods, replacing the platform implementation at link time.

#include <cstdint>
#include <string>

#include <gmock/gmock.h>
#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>

#include "support/MockRegistry.h"

namespace {
	using ::testing::Return;
	using testsupport::MockRegistry;

	struct DriveMock final {
		static inline testsupport::StrictFunctionMock<bool(std::int32_t)> move {};
	};

	struct TraceMock final {
		static inline testsupport::NiceFunctionMock<void(std::string)> write {};
	};

	// Test implementations: forward every call to the mock.
	bool driveMove(std::int32_t const position) {
		return DriveMock::move.get().Call(position);
	}

	void trace(char const* const pText) {
		TraceMock::write.get().Call(std::string {pText});
	}

	// Code under test.
	bool moveTwice() {
		trace("moving\r\n");
		return driveMove(10) && driveMove(20);
	}

	TEST(MockRegistryTest, StrictMockChecksOrderArgumentsAndReturnValues) {
		MockRegistry::resetAll();
		::testing::InSequence const sequence {};
		EXPECT_CALL(DriveMock::move.get(), Call(10)).WillOnce(Return(true));
		EXPECT_CALL(DriveMock::move.get(), Call(20)).WillOnce(Return(true));

		EXPECT_TRUE(moveTwice()); // the trace call needs no expectation: nice mock

		MockRegistry::resetAll();
	}

	TEST(MockRegistryTest, NiceMockStillChecksAnExpectationIfSet) {
		MockRegistry::resetAll();
		EXPECT_CALL(TraceMock::write.get(), Call("moving\r\n"));
		EXPECT_CALL(DriveMock::move.get(), Call(10)).WillOnce(Return(false));

		EXPECT_FALSE(moveTwice()); // stops after the first failed move

		MockRegistry::resetAll();
	}

	TEST(MockRegistryTest, ResetAllStartsWithFreshMocks) {
		MockRegistry::resetAll();
		EXPECT_CALL(DriveMock::move.get(), Call(1)).WillOnce(Return(true));
		EXPECT_TRUE(driveMove(1));

		MockRegistry::resetAll(); // the satisfied expectation is gone
		EXPECT_CALL(DriveMock::move.get(), Call(1)).WillOnce(Return(false));
		EXPECT_FALSE(driveMove(1));

		MockRegistry::resetAll();
	}

	TEST(MockRegistryTest, ResetAllReportsMissingCall) {
		MockRegistry::resetAll();
		EXPECT_NONFATAL_FAILURE(
		    {
			    EXPECT_CALL(DriveMock::move.get(), Call(5)).WillOnce(Return(true));
			    MockRegistry::resetAll(); // gmock verifies when the mock is destroyed
		    },
		    "never called");
	}

	TEST(MockRegistryTest, StrictMockReportsUnexpectedCall) {
		MockRegistry::resetAll();
		EXPECT_NONFATAL_FAILURE(static_cast<void>(driveMove(7)), "Uninteresting mock function call");
		MockRegistry::resetAll();
	}
} // namespace
