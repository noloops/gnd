// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "gnd/internal/AssertHandler.h"

namespace gnd::internal {
	// Test hook: output for EXPECT_DEATH, then terminate the process.
	// No abort(), so the MSVC debug CRT does not open a dialog.
	void core_assert_hook(config::ScopeId const scopeId, std::uint32_t const arg) noexcept {
		static_cast<void>(std::fprintf(stderr, "CORE_ASSERT scope=%lu arg=%lu;\n", static_cast<unsigned long>(scopeId),
		                               static_cast<unsigned long>(arg)));
		static_cast<void>(std::fflush(stderr));
		std::_Exit(EXIT_FAILURE);
	}
} // namespace gnd::internal
