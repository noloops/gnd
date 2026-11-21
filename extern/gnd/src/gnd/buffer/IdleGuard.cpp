// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "gnd/buffer/IdleGuard.h"

#include "gnd/CriticalSection.h"
#include "gnd/GndAsserts.h"

namespace gnd::buffer {

	IdleGuard::~IdleGuard() {
		CriticalSection const lock {};
		m_manager.m_present &= ~m_id;
		m_manager.m_busy &= ~m_id;
	}

	std::uint32_t IdleGuard::allocate(IdleManager& manager) noexcept {
		CriticalSection const lock {};
		std::uint32_t const id {~manager.m_present & (manager.m_present + 1U)}; // lowest zero bit; 0 if all are taken
		gnd_assert(id != 0U, GndAssertId::IdleGuardExhausted);
		manager.m_present |= id;
		return id;
	}
} // namespace gnd::buffer
