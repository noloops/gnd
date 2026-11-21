// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_APP_APPLICATIONHIGHPRIO_h
#define APP_APP_APPLICATIONHIGHPRIO_h

#include <array>
#include <cstdint>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"
#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/kojin/HighPrioModules.h"

namespace app {

	/// The high-priority context (PendSV): buffer, TimeoutManager, and the high-priority modules (generated struct
	/// kojin::HighPrioModules, routed by kojin::HighPrioModulesDispatch).
	class ApplicationHighPrio final {
	public:
		/// The buffers of this context report to idleManager whether they hold anything; it must outlive the context.
		explicit ApplicationHighPrio(gnd::buffer::IdleManager& idleManager) noexcept
		    : m_buffer {m_storage, idleManager} {}

		/// Buffers a message. Allowed from any context.
		void push(gnd::RawMsg const& rawMsg) noexcept;

		/// Processes all messages and all timers expired up to now (in the PendSV context).
		void work(gnd::timer::Tick now) noexcept;

		// Not copyable or movable.
		ApplicationHighPrio(ApplicationHighPrio const&)            = delete;
		ApplicationHighPrio& operator=(ApplicationHighPrio const&) = delete;
		ApplicationHighPrio(ApplicationHighPrio&&)                 = delete;
		ApplicationHighPrio& operator=(ApplicationHighPrio&&)      = delete;

	private:
		std::array<std::uint8_t, 256U> m_storage {};
		gnd::buffer::MessageBuffer m_buffer;
		gnd::timer::TimeoutManager m_timeoutManager {};
		// After the services: constructed after them, destroyed before them. One element per member of the
		// generated struct, in its order; the type is written out because the struct is an aggregate.
		kojin::HighPrioModules m_modules {ButtonModule {m_timeoutManager}, HighPrioTextModule {}};
	};
} // namespace app

#endif // APP_APP_APPLICATIONHIGHPRIO_h
