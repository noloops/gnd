// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef EXAMPLE1_TESTS_SUPPORT_TESTPSAL_h
#define EXAMPLE1_TESTS_SUPPORT_TESTPSAL_h

#include <cstdint>
#include <string>

#include "gnd/Dispatch.h"
#include "gnd/RawMsg.h"
#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/kojin/MsgDispatch.h"
#include "config/ModuleId.h"
#include "support/MsgSpy.h"

namespace testpsal {

	/// Observable state of the test PSAL (TestPsal.cpp).
	struct State final {
		gnd::timer::Tick tick {0U};
		std::uint32_t ledToggles {0U};
		bool highPrioLocked {false};                   // a psal::HighPrioLock is held
		std::uint32_t msgsSentWhileHighPrioLocked {0U}; // Dispatcher::sendMsg() calls while highPrioLocked
		std::string serialOutput {};
		testsupport::MsgSpy sentMsgs {}; // messages sent with Dispatcher::sendMsg()
	};

	State& state();
	void reset();
	void advanceTick(gnd::timer::Tick ticks);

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

#endif // EXAMPLE1_TESTS_SUPPORT_TESTPSAL_h
