// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_APPASSERTS_h
#define APP_APPASSERTS_h

#include <cstdint>

#include "gnd/internal/AssertHandler.h"

#include "config/ScopeId.h"

namespace app {

	/// Application assert IDs (scope AppScope), following the pattern of gnd/GndAsserts.h.
	enum class AppAssertId : std::uint32_t {
		UnexpectedTimeout = 2U, // Module received a timeout it does not know
		UnknownReceiver = 3U,   // ModuleId belongs to no context or module
		BufferFull = 4U,        // Message or signal buffer of a context is full (sizing error in this example)
		NoApplication = 5U,     // Message or high-priority context before main() created the Application
		UnexpectedSignal = 6U,  // Module received a signal it does not know
		UnknownBusUser = 7U,    // SharedBus::request() from a module that is not in the list of users
		BusRequestedTwice = 8U, // SharedBus::request() from the module that already owns the bus
		BusNotOwned = 9U,       // SharedBus: transfer or release() from a module that does not own the bus
		TransferRunning = 10U,  // SharedBus: transfer or release() while a transfer is still running
		SensorHookMisuse = 11U  // SensorModule hook: unknown state, second transfer in one call, error together
		                        // with a transfer, or pause with kStateIdle
	};

	inline void app_assert(bool const condition, AppAssertId const assertId) noexcept {
		gnd::internal::core_assert(condition, config::ScopeId::AppScope, assertId);
	}
} // namespace app

#endif // APP_APPASSERTS_h
