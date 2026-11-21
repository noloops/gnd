// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_DISPATCH_h
#define GND_DISPATCH_h

#include <type_traits>

#include "gnd/GndAsserts.h"
#include "gnd/RawMsg.h"
#include "gnd/TypeId.h"
#include "gnd/buffer/SignalBuffer.h"
#include "gnd/internal/CopyBytes.h"
#include "gnd/timer/TimeoutElement.h"

namespace gnd {

	/// Copies the message into a TMsg instance on the stack and calls handler.handleMsg(msg).
	/// Works the same for a RawMsg from a buffer and for one created directly with makeRawMsg().
	///
	/// Convention: the handler has one method per message type:  void handleMsg(TMsg const& msg).
	///
	/// TMsg is selected in the application (switch on rawMsg.typeId); this code only
	/// asserts that TypeId and size match.
	template <typename TMsg, typename THandler>
	inline void dispatch(RawMsg const& rawMsg, THandler& handler) noexcept {
		static_assert(std::is_trivially_copyable_v<TMsg>, "TMsg must be trivially copyable");
		static_assert(std::is_standard_layout_v<TMsg>, "TMsg must be standard layout");
		static_assert(TypeIdOf<TMsg>::kValue != TypeId {}, "type id 0 is reserved");

		bool const matches {(rawMsg.typeId == TypeIdOf<TMsg>::kValue) && (rawMsg.size == sizeof(TMsg))};
		gnd_dispatcher_assert(matches, rawMsg.receiver, rawMsg.typeId);

		TMsg msg {};
		internal::CopyBytes::copyBytes(&msg, rawMsg.pData, sizeof(TMsg));
		handler.handleMsg(msg);
	}

	/// Calls handler.handleTimeout(timerId) for an expired timer.
	///
	/// Convention: the handler has a method  void handleTimeout(timer::TimerId timerId)  and distinguishes
	/// its timers via switch (case KeepAliveTimer::kId: ...). The handler is selected in the application
	/// (switch on element.receiver).
	template <typename THandler>
	inline void dispatch(timer::TimeoutElement const& element, THandler& handler) noexcept {
		handler.handleTimeout(element.timerId);
	}

	/// Calls handler.handleSignal(signal) for a signal from a SignalBuffer.
	///
	/// Convention: only modules that receive signals have a method  void handleSignal(config::SignalId signal).
	/// It distinguishes the signals via switch; default asserts, since a module receives only the signals it
	/// expects. The handler is selected in the application (switch on element.receiver).
	template <typename THandler>
	inline void dispatch(buffer::SignalElement const& element, THandler& handler) noexcept {
		handler.handleSignal(element.signal);
	}
} // namespace gnd

#endif // GND_DISPATCH_h
