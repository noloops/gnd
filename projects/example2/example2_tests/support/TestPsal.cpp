// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Test PSAL: mock implementations of the PSAL interface and of the Dispatcher hooks. The link-time hook getTick()
// is in GndMocks.cpp.

#include "support/TestPsal.h"

#include "minerva/Dispatcher.h"

#include "psal/SerialPort.h"

namespace testpsal {
	State& state() {
		static State instance {};
		return instance;
	}

	void reset() {
		state() = State {};
	}

	void advanceTick(gnd::timer::Tick const ticks) {
		state().tick += ticks;
	}

	void completeTransfer(psal::I2c1::Result const result, std::vector<std::uint8_t> const& rx) {
		ASSERT_FALSE(state().transfers.empty());
		I2cTransfer const& transfer {state().transfers.back()};
		if (result == psal::I2c1::Result::Ok) {
			ASSERT_EQ(rx.size(), transfer.rxLength);
		}
		ASSERT_LE(rx.size(), transfer.rxLength);
		for (std::size_t i {0U}; i < rx.size(); ++i) {
			transfer.pRx[i] = rx[i];
		}
		state().i2cResult = result;
		state().i2cBusy = false;
	}

	::testing::AssertionResult verifyNextSignal(config::ModuleId const receiver, config::SignalId const signal) {
		auto& signals {state().sentSignals};
		if (signals.empty()) {
			return ::testing::AssertionFailure() << "no signal left";
		}
		gnd::buffer::SignalElement const sent {signals.front()};
		signals.erase(signals.begin());
		if ((sent.receiver != receiver) || (sent.signal != signal)) {
			return ::testing::AssertionFailure()
			       << "expected receiver " << static_cast<std::uint32_t>(receiver) << ", signal "
			       << static_cast<std::uint32_t>(signal) << ": actual receiver "
			       << static_cast<std::uint32_t>(sent.receiver) << ", signal " << static_cast<std::uint32_t>(sent.signal);
		}
		return ::testing::AssertionSuccess();
	}
} // namespace testpsal

namespace psal {
	// NOLINTNEXTLINE(bugprone-exception-escape): test mock, out-of-memory terminates here
	void SerialPort::write(char const* const pText) noexcept {
		testpsal::state().serialOutput += pText;
	}

	// NOLINTNEXTLINE(bugprone-exception-escape): test mock, out-of-memory terminates here
	void I2c1::startTransfer(config::ModuleId const moduleId, std::uint8_t const address,
	                         std::uint8_t const* const pTx, std::size_t const txLength, std::uint8_t* const pRx,
	                         std::size_t const rxLength) noexcept {
		testpsal::state().transfers.push_back(
		    testpsal::I2cTransfer {moduleId, address, std::vector<std::uint8_t>(pTx, pTx + txLength), pRx, rxLength});
		testpsal::state().i2cBusy = true;
	}

	bool I2c1::isBusy() noexcept {
		return testpsal::state().i2cBusy;
	}

	I2c1::Result I2c1::result() noexcept {
		return testpsal::state().i2cResult;
	}
} // namespace psal

namespace minerva {
	// NOLINTNEXTLINE(bugprone-exception-escape): test mock, out-of-memory terminates here
	void Dispatcher::sendRawMsg(gnd::RawMsg const& rawMsg) noexcept {
		testpsal::state().sentMsgs.record(rawMsg);
	}

	// NOLINTNEXTLINE(bugprone-exception-escape): test mock, out-of-memory terminates here
	void Dispatcher::sendSignal(config::ModuleId const receiver, config::SignalId const signal) noexcept {
		testpsal::state().sentSignals.push_back(gnd::buffer::SignalElement {receiver, signal});
	}
} // namespace minerva
