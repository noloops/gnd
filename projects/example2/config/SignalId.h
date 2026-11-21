// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_SIGNALID_h
#define CONFIG_SIGNALID_h

#include <cstdint>

namespace config {
	/// Signals (no payload). Only the high-priority context has a SignalBuffer, so only high-priority modules
	/// receive signals.
	///
	/// A signal means "check the state", not "exactly one event": the receiver checks the state of the sender
	/// (e.g. app::SharedBus::isOwner(), isBusy()) and ignores a signal that does not fit its own state.
	enum class SignalId : std::uint16_t {
		None = 0U,
		I2c1Ready = 1U, // the receiver now owns I2C1 (after app::I2c1Bus::request())
		I2c1Done = 2U   // the transfer on I2C1 has ended, also after an error (app::I2c1Bus::result())
	};
} // namespace config

#endif // CONFIG_SIGNALID_h
