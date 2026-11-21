// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_DISPATCHER_h
#define MINERVA_DISPATCHER_h

#include "gnd/RawMsg.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace minerva {

	/// Sends messages and signals: sendMsg() means "this message should be dispatched". The application
	/// buffers it and later passes it to the receiver via gnd::dispatch<T>().
	///
	/// May be called from any context, including interrupts (driver callbacks).
	/// Fire and forget: there is no feedback; the application decides what happens if the buffer is full.
	class Dispatcher final {
	public:
		/// makeRawMsg() checks at compile time that kReceiver handles TMsg (config::Accepts).
		template <config::ModuleId kReceiver, typename TMsg>
		static inline void sendMsg(TMsg const& msg) noexcept {
			sendRawMsg(gnd::makeRawMsg<kReceiver>(msg));
		}

		/// Sends a signal (no payload). The receiver is a runtime value, e.g. the module that currently owns a
		/// resource; there is no compile-time check. A receiver that does not expect the signal asserts in its
		/// handleSignal().
		///
		/// Defined by the application (link-time polymorphism): routes the signal to the SignalBuffer of the
		/// receiver's context. Only applications that use signals define it.
		static void sendSignal(config::ModuleId receiver, config::SignalId signal) noexcept;

	private:
		/// Defined by the application (link-time polymorphism): routes the message to the
		/// appropriate buffer based on the receiver.
		static void sendRawMsg(gnd::RawMsg const& rawMsg) noexcept;
	};
} // namespace minerva

#endif // MINERVA_DISPATCHER_h
