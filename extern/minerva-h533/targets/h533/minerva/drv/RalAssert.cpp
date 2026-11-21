// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// The hook of ral (extern/ral-stm32h5, ral/Errors.h): an assert of the register access layer at run time is
// passed on to the asserts of gnd, with the scope RalScope and the RalAssertId as the argument.

#include "ral/Errors.h"

#include "gnd/internal/AssertHandler.h"

#include "config/ScopeId.h"

#include <cstdint>

void ral::ral_assert_failed(ral::RalAssertId const assertId) noexcept {
	gnd::internal::core_assert_hook(config::ScopeId::RalScope, static_cast<std::uint32_t>(assertId));
}
