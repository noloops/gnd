// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_BUS_I2C1BUS_h
#define APP_BUS_I2C1BUS_h

#include "psal/I2c1.h"

#include "app/bus/SharedBus.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace app {

	/// I2C1 with the sensors of the X-NUCLEO-IKS4A1, shared by the sensor modules of the high-priority context.
	/// The instance lives in ApplicationHighPrio, which passes it to the sensor modules.
	using I2c1Bus = SharedBus<config::SignalId::I2c1Ready, psal::I2c1, config::ModuleId::Lps22dfModule,
	                          config::ModuleId::Lsm6dsv16xModule, config::ModuleId::Sht40Module,
	                          config::ModuleId::Stts22hModule>;
} // namespace app

#endif // APP_BUS_I2C1BUS_h
