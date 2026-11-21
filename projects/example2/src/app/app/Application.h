// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_APP_APPLICATION_h
#define APP_APP_APPLICATION_h

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"

#include "app/app/ApplicationHighPrio.h"
#include "app/app/ApplicationLowPrio.h"
#include "app/modules/BufferUsageSource.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace app {

	/// The application: both contexts with their modules.
	///
	/// Convention: every application has a class app::Application with this interface. The PSAL owns main(),
	/// creates exactly one instance and calls start() before enabling interrupts, work() in the main loop and
	/// workHighPrio() in the high-priority context. Dispatcher::sendRawMsg() forwards to push(),
	/// Dispatcher::sendSignal() to pushSignal(). Both then trigger the high-priority context (PendSV):
	/// sendRawMsg() if it has work (isHighPrioIdle()), sendSignal() always.
	///
	/// As BufferUsageSource, it reports the buffer usage of both contexts to ConsoleModule.
	class Application final : public BufferUsageSource {
	public:
		Application() noexcept = default;

		/// Starts the modules (once, before enabling interrupts).
		void start() noexcept;

		/// Buffers a message in the context of its receiver (ModuleId range). Allowed from any context.
		void push(gnd::RawMsg const& rawMsg) noexcept;

		/// Buffers a signal; only high-priority modules receive signals. Allowed from any context.
		void pushSignal(config::ModuleId receiver, config::SignalId signal) noexcept;

		/// Main context: processes low-priority messages.
		void work() noexcept;

		/// High-priority context: processes high-priority signals, messages and timeouts.
		void workHighPrio() noexcept;

		void takeBufferUsages(BufferUsages& usages) noexcept final;

		/// true if the high-priority context has no message (or signal) to process; timeouts do not count.
		/// Only with interrupts locked (main loop, Dispatcher::sendRawMsg()), see IdleManager::areAllIdle().
		[[nodiscard]] bool isHighPrioIdle() const noexcept {
			return m_highPrioIdle.areAllIdle();
		}

		/// true if the low-priority context has no message to process; timeouts do not count.
		/// Only with interrupts locked (main loop, Dispatcher::sendRawMsg()), see IdleManager::areAllIdle().
		[[nodiscard]] bool isLowPrioIdle() const noexcept {
			return m_lowPrioIdle.areAllIdle();
		}

		// Not copyable or movable.
		Application(Application const&)            = delete;
		Application& operator=(Application const&) = delete;
		Application(Application&&)                 = delete;
		Application& operator=(Application&&)      = delete;

	private:
		// Before the contexts: constructed first, destroyed last (the buffers hold a bit of their manager).
		gnd::buffer::IdleManager m_highPrioIdle {};
		gnd::buffer::IdleManager m_lowPrioIdle {};
		ApplicationHighPrio m_highPrio {m_highPrioIdle};
		ApplicationLowPrio m_lowPrio {m_lowPrioIdle, *this}; // ConsoleModule queries only after construction
	};
} // namespace app

#endif // APP_APP_APPLICATION_h
