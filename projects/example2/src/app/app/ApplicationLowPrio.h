// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_APP_APPLICATIONLOWPRIO_h
#define APP_APP_APPLICATIONLOWPRIO_h

#include <array>
#include <cstdint>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"

#include "app/kojin/LowPrioModules.h"
#include "app/modules/BufferUsageSource.h"

namespace app {

	/// The low-priority context (main): buffer and the low-priority modules (generated struct
	/// kojin::LowPrioModules, routed by kojin::LowPrioModulesDispatch).
	/// No signals (only the high-priority modules use them) and no TimeoutManager (no module here uses timers).
	class ApplicationLowPrio final {
	public:
		/// The buffers of this context report to idleManager whether they hold anything; it must outlive the context.
		/// ConsoleModule queries bufferUsageSource, which must outlive the context as well.
		ApplicationLowPrio(gnd::buffer::IdleManager& idleManager, BufferUsageSource& bufferUsageSource) noexcept
		    : m_buffer {m_storage, idleManager}, m_modules {ConsoleModule {bufferUsageSource}} {}

		/// Starts the modules (once, before enabling interrupts).
		void start() noexcept;

		/// Buffers a message. Allowed from any context.
		void push(gnd::RawMsg const& rawMsg) noexcept;

		/// Processes all messages (in the main context).
		void work() noexcept;

		/// Peak since the last call (then a new measurement starts) and capacity. Allowed from any context.
		[[nodiscard]] BufferUsage getMessageBufferUsage() noexcept {
			return BufferUsage {m_buffer.takePeak(), m_buffer.capacity()};
		}

		// Not copyable or movable.
		ApplicationLowPrio(ApplicationLowPrio const&)            = delete;
		ApplicationLowPrio& operator=(ApplicationLowPrio const&) = delete;
		ApplicationLowPrio(ApplicationLowPrio&&)                 = delete;
		ApplicationLowPrio& operator=(ApplicationLowPrio&&)      = delete;

	private:
		std::array<std::uint8_t, 512U> m_storage {};
		gnd::buffer::MessageBuffer m_buffer;
		kojin::LowPrioModules m_modules; // aggregate: one element per member, the type written out
	};
} // namespace app

#endif // APP_APP_APPLICATIONLOWPRIO_h
