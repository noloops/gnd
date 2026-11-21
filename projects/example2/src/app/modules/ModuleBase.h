// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_MODULEBASE_h
#define APP_MODULES_MODULEBASE_h

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"
#include "gnd/timer/Timer.h"

#include "config/ModuleId.h"

namespace app {

	/// Base class of modules with timers. Hides the reference to the TimeoutManager of the module's own context
	/// and always supplies its own ModuleId: a module cannot start timeouts with another module's ModuleId or in
	/// the wrong context.
	class ModuleBase {
	public:
		// Not copyable or movable.
		ModuleBase(ModuleBase const&)            = delete;
		ModuleBase& operator=(ModuleBase const&) = delete;
		ModuleBase(ModuleBase&&)                 = delete;
		ModuleBase& operator=(ModuleBase&&)      = delete;
	protected:
		ModuleBase(config::ModuleId const moduleId, gnd::timer::TimeoutManager& timeoutManager) noexcept
		    : m_moduleId {moduleId}, m_timeoutManager {timeoutManager} {}

		~ModuleBase() = default;

		/// The module's own ModuleId, e.g. for a PSAL resource that the module reserves.
		[[nodiscard]] config::ModuleId moduleId() const noexcept {
			return m_moduleId;
		}

		void startTimer(gnd::timer::TimerBase& timer, gnd::timer::Tick const duration) noexcept {
			m_timeoutManager.start(m_moduleId, timer, duration);
		}

		void stopTimer(gnd::timer::TimerBase& timer) noexcept {
			m_timeoutManager.stop(timer);
		}

	private:
		config::ModuleId const m_moduleId;
		gnd::timer::TimeoutManager& m_timeoutManager;
	};
} // namespace app

#endif // APP_MODULES_MODULEBASE_h
