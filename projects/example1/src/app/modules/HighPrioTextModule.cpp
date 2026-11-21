// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/HighPrioTextModule.h"

#include "psal/SerialPort.h"

namespace app {

	void HighPrioTextModule::handleMsg(messages::PrintHighPrioText const& msg) noexcept {
		static_cast<void>(msg); // the message carries no data
		psal::SerialPort::write(kText);
	}
} // namespace app
