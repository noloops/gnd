// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_I2C1_h
#define PSAL_I2C1_h

#include <cstddef>
#include <cstdint>

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace app {
	template <config::SignalId kReadySignal, typename TBus, config::ModuleId... kUsers>
	class SharedBus;
} // namespace app

namespace psal {

	/// I2C bus with the sensors of the X-NUCLEO-IKS4A1 (Nucleo-H533RE: I2C1, PB6 = SCL, PB7 = SDA, 400 kHz).
	///
	/// Only the platform-specific part: one transfer at a time, each one ends with the signal I2c1Done to the
	/// module passed to startTransfer(), also after an error. The modules use the bus through app::SharedBus
	/// (reservation, owner checks), which is the only friend.
	///
	/// Implementation: platform PSAL (targets/<platform>/psal).
	class I2c1 final {
	public:
		enum class Result : std::uint8_t {
			Ok = 0U,
			Nack = 1U, // no answer at the address (or a data byte was not acknowledged)
			Error = 2U // bus error, arbitration lost or clock timeout
		};

		// Largest number of bytes to write or to read in one transfer.
		static constexpr std::size_t kMaxLength {255U};

	private:
		/// Writes txLength bytes and then, after a repeated start, reads rxLength bytes; either part may be empty,
		/// but not both. Preconditions: !isBusy(), both lengths <= kMaxLength. The buffers must remain valid until
		/// I2c1Done, which goes to moduleId.
		static void startTransfer(config::ModuleId moduleId, std::uint8_t address, std::uint8_t const* pTx,
		                          std::size_t txLength, std::uint8_t* pRx, std::size_t rxLength) noexcept;

		/// true while a transfer is running.
		[[nodiscard]] static bool isBusy() noexcept;

		/// Result of the last transfer; valid while !isBusy().
		[[nodiscard]] static Result result() noexcept;

		template <config::SignalId kReadySignal, typename TBus, config::ModuleId... kUsers>
		friend class ::app::SharedBus;
	};
} // namespace psal

#endif // PSAL_I2C1_h
