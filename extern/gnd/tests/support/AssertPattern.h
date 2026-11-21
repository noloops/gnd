// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef TESTS_SUPPORT_ASSERTPATTERN_h
#define TESTS_SUPPORT_ASSERTPATTERN_h

#include <cstdint>
#include <string>

#include "gnd/GndAsserts.h"
#include "gnd/TypeId.h"

#include "config/ErrorId.h"
#include "config/ModuleId.h"
#include "config/ScopeId.h"

namespace testsupport {
	/// Expected output of the test hook for EXPECT_DEATH.
	inline std::string assertPattern(config::ScopeId const scopeId, std::uint32_t const arg) {
		return "CORE_ASSERT scope=" + std::to_string(static_cast<std::uint32_t>(scopeId)) +
		       " arg=" + std::to_string(arg) + ";";
	}

	/// gnd_assert from gnd
	inline std::string assertPattern(gnd::GndAssertId const assertId) {
		return assertPattern(config::ScopeId::GndScope, static_cast<std::uint32_t>(assertId));
	}

	/// gnd_status_assert from gnd
	inline std::string statusAssertPattern(config::ErrorId const errorId) {
		return assertPattern(config::ScopeId::GndStatusScope, static_cast<std::uint32_t>(errorId));
	}

	/// gnd_dispatcher_assert from gnd
	inline std::string dispatcherAssertPattern(config::ModuleId const receiver, gnd::TypeId const typeId) {
		std::uint32_t const arg {(static_cast<std::uint32_t>(receiver) << 16U) | static_cast<std::uint32_t>(typeId)};
		return assertPattern(config::ScopeId::GndDispatcherScope, arg);
	}
} // namespace testsupport

#endif // TESTS_SUPPORT_ASSERTPATTERN_h
