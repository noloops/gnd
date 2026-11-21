// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_GNDASSERTS_h
#define GND_GNDASSERTS_h

#include <cstdint>

#include "gnd/TypeId.h"
#include "gnd/internal/AssertHandler.h"

#include "config/ErrorId.h"
#include "config/ModuleId.h"
#include "config/ScopeId.h"

namespace gnd {

	/// Asserts from gnd. They trigger the application's assert hook when condition is false
	/// and are always active.
	///
	/// Each module defines its own asserts in the same style, with its own prefix and scope,
	/// e.g. AppAsserts.h with AppAssertId and app_assert().

	/// Assert IDs for gnd_assert(). Strictly separate from the status config::ErrorIds.
	enum class GndAssertId : std::uint32_t {
		BufferReleaseWithoutPeek = 1U,    // MessageBuffer::release() without a previous successful peek()
		BufferMessageTooLarge = 2U,       // MessageBuffer::push(): message would not fit even in empty storage
		TimerNotOwned = 3U,               // TimeoutManager: running timer belongs to a different TimeoutManager
		TimerDurationTooLong = 4U,        // TimeoutManager::start(): duration greater than TimeoutManager::kMaxDuration
		TimerDestroyedWhileRunning = 5U,  // TimerBase::~TimerBase(): timer was destroyed while still running
		IdleGuardExhausted = 6U           // IdleManager: more than 32 guards (buffers) at the same time
	};

	/// General assert from gnd (scope GndScope).
	inline void gnd_assert(bool const condition, GndAssertId const assertId) noexcept {
		internal::core_assert(condition, config::ScopeId::GndScope, assertId);
	}

	/// Status assert (scope GndStatusScope): status was not checked; reports the status ErrorId.
	inline void gnd_status_assert(bool const condition, config::ErrorId const errorId) noexcept {
		internal::core_assert(condition, config::ScopeId::GndStatusScope, errorId);
	}

	/// Dispatcher assert (scope GndDispatcherScope): TypeId or size does not match;
	/// reports the element's receiver (upper 16 bits) and TypeId (lower 16 bits).
	inline void gnd_dispatcher_assert(bool const condition, config::ModuleId const receiver,
	                                    TypeId const typeId) noexcept {
		internal::core_assert(condition, config::ScopeId::GndDispatcherScope, receiver, typeId);
	}
} // namespace gnd

#endif // GND_GNDASSERTS_h
