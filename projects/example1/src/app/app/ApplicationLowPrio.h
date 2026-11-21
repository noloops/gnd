// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_APP_APPLICATIONLOWPRIO_h
#define APP_APP_APPLICATIONLOWPRIO_h

#include <array>
#include <cstdint>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"
#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/kojin/LowPrioModules.h"

namespace app {

	/// The low-priority context (main): buffer, TimeoutManager, and the low-priority modules (generated struct
	/// kojin::LowPrioModules, routed by kojin::LowPrioModulesDispatch).
	class ApplicationLowPrio final {
	public:
		/// The buffers of this context report to idleManager whether they hold anything; it must outlive the context.
		explicit ApplicationLowPrio(gnd::buffer::IdleManager& idleManager) noexcept
		    : m_buffer {m_storage, idleManager} {}

		/// Starts the modules (once, before enabling interrupts).
		void start() noexcept;

		/// Buffers a message. Allowed from any context.
		void push(gnd::RawMsg const& rawMsg) noexcept;

		/// Processes all messages and all timers expired up to now (in the main context).
		void work(gnd::timer::Tick now) noexcept;

		// Not copyable or movable.
		ApplicationLowPrio(ApplicationLowPrio const&)            = delete;
		ApplicationLowPrio& operator=(ApplicationLowPrio const&) = delete;
		ApplicationLowPrio(ApplicationLowPrio&&)                 = delete;
		ApplicationLowPrio& operator=(ApplicationLowPrio&&)      = delete;

	private:
		std::array<std::uint8_t, 512U> m_storage {};
		gnd::buffer::MessageBuffer m_buffer;
		gnd::timer::TimeoutManager m_timeoutManager {};
		// After the services: constructed after them, destroyed before them. One element per member of the
		// generated struct, in its order; the type is written out because the struct is an aggregate.
		kojin::LowPrioModules m_modules {ConsoleModule {}, LedModule {m_timeoutManager}};
	};
} // namespace app

#endif // APP_APP_APPLICATIONLOWPRIO_h
