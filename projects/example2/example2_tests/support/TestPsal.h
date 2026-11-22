// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef EXAMPLE2_TESTS_SUPPORT_TESTPSAL_h
#define EXAMPLE2_TESTS_SUPPORT_TESTPSAL_h

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "gnd/Dispatch.h"
#include "gnd/RawMsg.h"
#include "gnd/buffer/SignalBuffer.h"
#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "psal/I2c1.h"

#include "app/kojin/MsgDispatch.h"
#include "config/ModuleId.h"
#include "config/SignalId.h"
#include "support/MsgSpy.h"

namespace testpsal {

	/// A transfer started with psal::I2c1::startTransfer().
	struct I2cTransfer final {
		config::ModuleId moduleId {};
		std::uint8_t address {0U};
		std::vector<std::uint8_t> tx {};
		std::uint8_t* pRx {nullptr};
		std::size_t rxLength {0U};
	};

	/// Observable state of the test PSAL (TestPsal.cpp).
	///
	/// psal::I2c1 is a mock: startTransfer() records the transfer, the test ends it with completeTransfer(). The
	/// modules use the real app::I2c1Bus on top of it. Signals are only recorded; the test delivers them itself.
	struct State final {
		gnd::timer::Tick tick {0U};
		std::string serialOutput {};
		testsupport::MsgSpy sentMsgs {};                             // sent with Dispatcher::sendMsg()
		std::vector<gnd::buffer::SignalElement> sentSignals {}; // sent with Dispatcher::sendSignal()

		bool i2cBusy {false};
		psal::I2c1::Result i2cResult {psal::I2c1::Result::Ok};
		std::vector<I2cTransfer> transfers {};
	};

	State& state();
	void reset();
	void advanceTick(gnd::timer::Tick ticks);

	/// Ends the last transfer: copies rx into its receive buffer and sets the result (as the driver does before
	/// it sends I2c1Done).
	void completeTransfer(psal::I2c1::Result result, std::vector<std::uint8_t> const& rx = {});

	/// Checks the oldest signal sent with Dispatcher::sendSignal() and removes it, even if the check fails.
	[[nodiscard]] ::testing::AssertionResult verifyNextSignal(config::ModuleId receiver, config::SignalId signal);

	/// Delivers msg to the module the same way the context composition does: RawMsg -> generated
	/// handleRawMsg() -> dispatch<TMsg>() -> module.handleMsg(msg). A message the module does not
	/// handle triggers the UnexpectedMessage assert.
	///
	/// makeRawMsg() checks at compile time that kReceiver handles TMsg. kReceiver must be the ModuleId of module.
	template <config::ModuleId kReceiver, typename TModule, typename TMsg>
	void deliver(TModule& module, TMsg const& msg) {
		kojin::handleRawMsg(module, gnd::makeRawMsg<kReceiver>(msg));
	}

	/// Like deliver(), but without the check by makeRawMsg(): only for tests that deliver a message the
	/// module does not handle (UnexpectedMessage). handleRawMsg() does not evaluate the receiver, so
	/// ModuleId::None is used.
	template <typename TModule, typename TMsg>
	void deliverUnsafe(TModule& module, TMsg const& msg) {
		gnd::RawMsg const rawMsg {config::ModuleId::None, gnd::TypeIdOf<TMsg>::kValue,
		                                 static_cast<std::uint16_t>(sizeof(TMsg)), &msg};
		kojin::handleRawMsg(module, rawMsg);
	}

	/// Delivers a signal to the module the same way the context composition does.
	template <typename TModule>
	void deliverSignal(TModule& module, config::ModuleId const receiver, config::SignalId const signal) {
		gnd::dispatch(gnd::buffer::SignalElement {receiver, signal}, module);
	}

	/// Delivers all timeouts of timeoutManager expired up to now to the module, the same way the context
	/// composition does: TimeoutElement -> dispatch() -> module.handleTimeout(timerId).
	template <typename TModule>
	void runTimeouts(gnd::timer::TimeoutManager& timeoutManager, TModule& module) {
		gnd::timer::TimeoutElement timeout {};
		while (timeoutManager.nextTimeout(gnd::timer::getTick(), timeout)) {
			gnd::dispatch(timeout, module);
		}
	}
} // namespace testpsal

#endif // EXAMPLE2_TESTS_SUPPORT_TESTPSAL_h
