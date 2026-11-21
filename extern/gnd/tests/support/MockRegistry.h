// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef TESTS_SUPPORT_MOCKREGISTRY_h
#define TESTS_SUPPORT_MOCKREGISTRY_h

#include <memory>

#include <gmock/gmock.h>

namespace testsupport {

	/// Mocks for PSAL methods that a test program replaces at link time (London style): the test implementation of
	/// a PSAL method forwards each call to a mock, e.g.
	///
	///     struct MainDriveMock final {                        // in the product's tests
	///         static inline StrictFunctionMock<bool(bool)> stop {};
	///     };
	///     bool MainDrive::stop(bool const force) noexcept {   // replaces the platform implementation
	///         return MainDriveMock::stop.get().Call(force);
	///     }
	///
	/// A mock is created on first use. resetAll() destroys all mocks; gmock then verifies their expectations. Every
	/// test calls resetAll() explicitly at its start and at its end: if a test forgets the end, its open expectations
	/// are reported by the next test, they are never lost.
	///
	/// Needs gmock (BUILD_GMOCK); requires that tests do not use mocks from several threads at the same time.
	class MockRegistry {
	public:
		static void resetAll() noexcept;

		// Not copyable or movable.
		MockRegistry(MockRegistry const&)            = delete;
		MockRegistry& operator=(MockRegistry const&) = delete;
		MockRegistry(MockRegistry&&)                 = delete;
		MockRegistry& operator=(MockRegistry&&)      = delete;

	protected:
		MockRegistry();
		virtual ~MockRegistry();

		virtual void reset() noexcept = 0;
	};

	/// Place for one mock of type TMock (see the aliases below), created on first use, destroyed by resetAll().
	template <typename TMock>
	class MockSlot final : public MockRegistry {
	public:
		MockSlot() = default;

		TMock& get() {
			if (!m_pMock) {
				m_pMock = std::make_unique<TMock>();
			}
			return *m_pMock;
		}

	private:
		void reset() noexcept final {
			m_pMock.reset();
		}

		std::unique_ptr<TMock> m_pMock {};
	};

	/// Mock of one method with the given signature, e.g. StrictFunctionMock<bool(std::int32_t, std::uint16_t)>.
	/// Strict: every call must be expected. For methods whose calls matter (e.g. actuators).
	template <typename Signature>
	using StrictFunctionMock = MockSlot<::testing::StrictMock<::testing::MockFunction<Signature>>>;

	/// Nice: calls without expectation are allowed. For methods that most tests do not care about (e.g. trace
	/// output); a test that does care still sets an expectation.
	template <typename Signature>
	using NiceFunctionMock = MockSlot<::testing::NiceMock<::testing::MockFunction<Signature>>>;
} // namespace testsupport

#endif // TESTS_SUPPORT_MOCKREGISTRY_h
