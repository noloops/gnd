// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Tests of app::SharedBus with a fake bus instead of psal::I2c1. SharedBus sends its signals through the mocked
// Dispatcher::sendSignal() (support/TestPsal).

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "app/AppAsserts.h"
#include "app/bus/SharedBus.h"

#include "support/AssertPattern.h"
#include "support/TestPsal.h"

namespace {
	using config::ModuleId;
	using config::SignalId;

	/// Fake platform part: records the transfers; busy until the test ends the transfer.
	struct FakeBus final {
		enum class Result : std::uint8_t {
			Ok,
			Nack
		};

		struct Transfer final {
			ModuleId moduleId;
			std::uint8_t address;
			std::vector<std::uint8_t> tx;
			std::size_t rxLength;
		};

		static constexpr std::size_t kMaxLength {4U};

		static void startTransfer(ModuleId const moduleId, std::uint8_t const address, std::uint8_t const* const pTx,
		                          std::size_t const txLength, std::uint8_t* const /*pRx*/,
		                          std::size_t const rxLength) noexcept {
			transfers.push_back(Transfer {moduleId, address, std::vector<std::uint8_t>(pTx, pTx + txLength), rxLength});
			busy = true;
		}

		static bool isBusy() noexcept {
			return busy;
		}

		static Result result() noexcept {
			return Result::Nack;
		}

		static inline bool busy {false};
		static inline std::vector<Transfer> transfers {};
	};

	/// Two users; ConsoleModule only stands in for a second sensor module.
	using Bus = app::SharedBus<SignalId::I2c1Ready, FakeBus, ModuleId::Stts22hModule, ModuleId::ConsoleModule>;

	std::string appAssertPattern(app::AppAssertId const assertId) {
		return testsupport::assertPattern(config::ScopeId::AppScope, static_cast<std::uint32_t>(assertId));
	}

	class SharedBusTest : public ::testing::Test {
	protected:
		void SetUp() override {
			testpsal::reset();
			FakeBus::busy = false;
			FakeBus::transfers.clear();
		}

		Bus m_bus {};
	};

	TEST_F(SharedBusTest, FreeBusIsGrantedRightAway) {
		m_bus.request(ModuleId::Stts22hModule);
		EXPECT_TRUE(testpsal::verifyNextSignal(ModuleId::Stts22hModule, SignalId::I2c1Ready));
		EXPECT_TRUE(m_bus.isOwner(ModuleId::Stts22hModule));
		EXPECT_FALSE(m_bus.isOwner(ModuleId::ConsoleModule));
	}

	TEST_F(SharedBusTest, ReleasePassesBusToWaitingModule) {
		m_bus.request(ModuleId::Stts22hModule);
		m_bus.request(ModuleId::ConsoleModule);
		m_bus.request(ModuleId::ConsoleModule); // already waiting: keeps its place
		EXPECT_TRUE(testpsal::verifyNextSignal(ModuleId::Stts22hModule, SignalId::I2c1Ready));
		EXPECT_TRUE(testpsal::state().sentSignals.empty());

		m_bus.release(ModuleId::Stts22hModule);
		EXPECT_TRUE(testpsal::verifyNextSignal(ModuleId::ConsoleModule, SignalId::I2c1Ready));
		EXPECT_TRUE(m_bus.isOwner(ModuleId::ConsoleModule));

		m_bus.release(ModuleId::ConsoleModule);
		EXPECT_TRUE(testpsal::state().sentSignals.empty());
		EXPECT_FALSE(m_bus.isOwner(ModuleId::ConsoleModule));
		EXPECT_FALSE(m_bus.isOwner(ModuleId::None));
	}

	TEST_F(SharedBusTest, TransfersAndStateAreForwardedToTheBus) {
		constexpr std::array<std::uint8_t, 2U> kTx {0x10U, 0x20U};
		std::array<std::uint8_t, 3U> rx {};
		m_bus.request(ModuleId::Stts22hModule);

		m_bus.writeRead(ModuleId::Stts22hModule, 0x38U, kTx, rx);
		EXPECT_TRUE(m_bus.isBusy());
		ASSERT_EQ(FakeBus::transfers.size(), 1U);
		EXPECT_EQ(FakeBus::transfers[0U].moduleId, ModuleId::Stts22hModule);
		EXPECT_EQ(FakeBus::transfers[0U].address, 0x38U);
		EXPECT_EQ(FakeBus::transfers[0U].tx, (std::vector<std::uint8_t> {0x10U, 0x20U}));
		EXPECT_EQ(FakeBus::transfers[0U].rxLength, 3U);

		FakeBus::busy = false;
		m_bus.write(ModuleId::Stts22hModule, 0x38U, kTx);
		ASSERT_EQ(FakeBus::transfers.size(), 2U);
		EXPECT_EQ(FakeBus::transfers[1U].rxLength, 0U);
		EXPECT_EQ(m_bus.result(), FakeBus::Result::Nack);
	}

	TEST(SharedBusDeathTest, OwnerMustNotRequestAgain) {
		Bus bus {};
		bus.request(ModuleId::Stts22hModule);
		EXPECT_DEATH(bus.request(ModuleId::Stts22hModule), appAssertPattern(app::AppAssertId::BusRequestedTwice));
	}

	TEST(SharedBusDeathTest, OnlyUsersMayRequest) {
		app::SharedBus<SignalId::I2c1Ready, FakeBus, ModuleId::Stts22hModule> bus {};
		EXPECT_DEATH(bus.request(ModuleId::ConsoleModule), appAssertPattern(app::AppAssertId::UnknownBusUser));
	}

	TEST(SharedBusDeathTest, OnlyOwnerMayReleaseOrTransfer) {
		constexpr std::array<std::uint8_t, 1U> kTx {0x01U};
		Bus bus {};
		EXPECT_DEATH(bus.release(ModuleId::Stts22hModule), appAssertPattern(app::AppAssertId::BusNotOwned));
		bus.request(ModuleId::Stts22hModule);
		EXPECT_DEATH(bus.release(ModuleId::ConsoleModule), appAssertPattern(app::AppAssertId::BusNotOwned));
		EXPECT_DEATH(bus.write(ModuleId::ConsoleModule, 0x38U, kTx), appAssertPattern(app::AppAssertId::BusNotOwned));
	}

	TEST(SharedBusDeathTest, NoTransferOrReleaseWhileTransferIsRunning) {
		constexpr std::array<std::uint8_t, 1U> kTx {0x01U};
		Bus bus {};
		bus.request(ModuleId::Stts22hModule);
		FakeBus::busy = true;
		EXPECT_DEATH(bus.write(ModuleId::Stts22hModule, 0x38U, kTx),
		             appAssertPattern(app::AppAssertId::TransferRunning));
		EXPECT_DEATH(bus.release(ModuleId::Stts22hModule), appAssertPattern(app::AppAssertId::TransferRunning));
		FakeBus::busy = false;
	}
} // namespace
