// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_APP_APPLICATIONHIGHPRIO_h
#define APP_APP_APPLICATIONHIGHPRIO_h

#include <array>
#include <cstdint>

#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"
#include "gnd/buffer/SignalBuffer.h"
#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"

#include "app/bus/I2c1Bus.h"
#include "app/kojin/HighPrioModules.h"
#include "app/modules/BufferUsageSource.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace app {

	/// The high-priority context (PendSV): signal and message buffer, TimeoutManager, the shared I2C1 bus, and the
	/// high-priority modules (generated struct kojin::HighPrioModules, routed by kojin::HighPrioModulesDispatch).
	///
	/// Signals have priority: before each message and each timeout, all pending signals are processed. A signal
	/// can therefore overtake a message that was sent before it.
	///
	/// Only the modules that receive a reference to m_i2c1Bus can use the bus, and only modules of this context
	/// can receive it.
	class ApplicationHighPrio final {
	public:
		/// The buffers of this context report to idleManager whether they hold anything; it must outlive the context.
		explicit ApplicationHighPrio(gnd::buffer::IdleManager& idleManager) noexcept
		    : m_signalBuffer {m_signalStorage, idleManager}, m_buffer {m_storage, idleManager} {}

		/// Starts the modules (once, before enabling interrupts).
		void start() noexcept;

		/// Buffers a message. Allowed from any context.
		void push(gnd::RawMsg const& rawMsg) noexcept;

		/// Buffers a signal. Allowed from any context.
		void pushSignal(config::ModuleId receiver, config::SignalId signal) noexcept;

		/// Processes all signals, messages and timers expired up to now (in the PendSV context).
		void work(gnd::timer::Tick now) noexcept;

		/// Peak since the last call (then a new measurement starts) and capacity. Allowed from any context.
		[[nodiscard]] BufferUsage getMessageBufferUsage() noexcept {
			return BufferUsage {m_buffer.takePeak(), m_buffer.capacity()};
		}

		/// Like getMessageBufferUsage(), for the signal buffer.
		[[nodiscard]] BufferUsage getSignalBufferUsage() noexcept {
			return BufferUsage {m_signalBuffer.takePeak(), m_signalBuffer.capacity()};
		}

		// Not copyable or movable.
		ApplicationHighPrio(ApplicationHighPrio const&)            = delete;
		ApplicationHighPrio& operator=(ApplicationHighPrio const&) = delete;
		ApplicationHighPrio(ApplicationHighPrio&&)                 = delete;
		ApplicationHighPrio& operator=(ApplicationHighPrio&&)      = delete;

	private:
		// At most one signal per bus and module is pending (one transfer at a time, one reservation at a
		// time), so a few elements are enough.
		std::array<gnd::buffer::SignalElement, 8U> m_signalStorage {};
		gnd::buffer::SignalBuffer m_signalBuffer;
		std::array<std::uint8_t, 256U> m_storage {};
		gnd::buffer::MessageBuffer m_buffer;
		gnd::timer::TimeoutManager m_timeoutManager {};
		I2c1Bus m_i2c1Bus {};
		// After the services: constructed after them, destroyed before them. One element per member of the
		// generated struct, in its order; the type is written out because the struct is an aggregate.
		kojin::HighPrioModules m_modules {Stts22hModule {m_timeoutManager, m_i2c1Bus},
		                                     Lps22dfModule {m_timeoutManager, m_i2c1Bus},
		                                     Sht40Module {m_timeoutManager, m_i2c1Bus},
		                                     Lsm6dsv16xModule {m_timeoutManager, m_i2c1Bus}};
	};
} // namespace app

#endif // APP_APP_APPLICATIONHIGHPRIO_h
