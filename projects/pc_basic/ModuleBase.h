// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MODULEBASE_h
#define MODULEBASE_h

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"
#include "gnd/timer/Timer.h"

#include "config/ModuleId.h"

/// Base class of this application's modules (not part of gnd).
/// Hides the reference to the TimeoutManager and always supplies the module's own ModuleId,
/// so a module cannot start timeouts with another module's ModuleId.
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

#endif // MODULEBASE_h
