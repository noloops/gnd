// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef TESTS_TESTMODULES_h
#define TESTS_TESTMODULES_h

#include <cstdint>

#include "gnd/timer/Timer.h"

#include "TestMessages.h"
#include "config/SignalId.h"

namespace testmodule {

	/// Records what a test module receives. The messages each module handles are registered in config::Accepts
	/// (config/TypeIds.h of the test program); ModuleB handles fewer messages than ModuleA.
	class TestModule {
	public:
		void handleMsg(testmsg::Msg4 const& msg) noexcept {
			m_lastMsg4 = msg.value;
			++m_calls;
		}

		void handleMsg(testmsg::Msg12 const& msg) noexcept {
			m_lastMsg12Sum = msg.sequence + msg.a + msg.b;
			++m_calls;
		}

		void handleMsg(testmsg::Msg24 const& /*msg*/) noexcept {
			++m_calls;
		}

		void handleTimeout(gnd::timer::TimerId const timerId) noexcept {
			m_lastTimerId = timerId;
			++m_calls;
		}

		void handleSignal(config::SignalId const signal) noexcept {
			m_lastSignal = signal;
			++m_calls;
		}

		std::uint32_t m_lastMsg4 {0U};
		std::uint32_t m_lastMsg12Sum {0U};
		gnd::timer::TimerId m_lastTimerId {};
		config::SignalId m_lastSignal {};
		std::uint32_t m_calls {0U};
	};

	/// Receiver config::ModuleId::ModuleA: handles all test messages.
	class ModuleA final : public TestModule {
	public:
		using TestModule::handleMsg;

		void handleMsg(testmsg::Msg1 const& /*msg*/) noexcept {
			++m_calls;
		}

		void handleMsg(testmsg::Msg5 const& /*msg*/) noexcept {
			++m_calls;
		}

		void handleMsg(testmsg::Msg100 const& /*msg*/) noexcept {
			++m_calls;
		}
	};

	/// Receiver config::ModuleId::ModuleB: handles Msg4, Msg12 and Msg24 only.
	class ModuleB final : public TestModule {};
} // namespace testmodule

#endif // TESTS_TESTMODULES_h
