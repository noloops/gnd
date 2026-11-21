// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_SERIALPORT_h
#define PSAL_SERIALPORT_h

namespace app {
	class ConsoleModule;
	class HighPrioTextModule;
} // namespace app

namespace psal {

	/// Serial connection to the PC (Nucleo-H533RE: USART2 via the ST-LINK virtual COM port, 115200 8N1).
	/// Received bytes arrive at ConsoleModule as minerva::SerialRx.
	class SerialPort final {
	private:
		/// Sends a null-terminated string (blocking).
		static void write(char const* pText) noexcept;

		friend class ::app::ConsoleModule;
		friend class ::app::HighPrioTextModule;
	};
} // namespace psal

#endif // PSAL_SERIALPORT_h
