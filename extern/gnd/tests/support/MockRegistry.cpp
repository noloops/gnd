// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "support/MockRegistry.h"

#include <algorithm>
#include <list>

namespace testsupport {

	namespace {
		/// Function-local: constructed by the first (static) MockSlot, so it outlives all of them.
		std::list<MockRegistry*>& registeredMocks() noexcept {
			static std::list<MockRegistry*> mocks {};
			return mocks;
		}
	} // namespace

	void MockRegistry::resetAll() noexcept {
		for (MockRegistry* const pMock : registeredMocks()) {
			pMock->reset();
		}
	}

	MockRegistry::MockRegistry() {
		registeredMocks().push_back(this);
	}

	MockRegistry::~MockRegistry() {
		std::list<MockRegistry*>& mocks {registeredMocks()};
		auto const it {std::find(mocks.begin(), mocks.end(), this)};
		if (it != mocks.end()) {
			mocks.erase(it);
		}
	}
} // namespace testsupport
