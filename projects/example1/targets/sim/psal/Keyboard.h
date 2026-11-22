// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef PSAL_SIM_KEYBOARD_h
#define PSAL_SIM_KEYBOARD_h

#include <cstdint>
#include <optional>

namespace psal::sim {

	/// One key press, decoded the same way on Windows (console) and POSIX (terminal).
	struct Key final {
		enum class Type : std::uint8_t {
			Character, ///< character as a terminal sends it: Enter = '\r', Backspace = '\b' or DEL (0x7F)
			Function,  ///< F1 .. F12
			Escape,    ///< Esc alone
			Other      ///< arrow keys, Alt combinations etc.: ignored by the simulations
		};

		Type type;
		char character;      ///< Type::Character only
		std::uint8_t number; ///< Type::Function only: 1 = F1 .. 12 = F12
	};

	/// The keyboard of the console, read without waiting and without echo. There must be at most one object; while
	/// it exists, the console is in this mode. POSIX: the terminal is switched to raw input (no line buffering, no
	/// echo, CR is not translated); the destructor restores it, also Ctrl+C does. If the input is not a terminal,
	/// no keys are delivered.
	class Keyboard final {
	public:
		Keyboard() noexcept;
		~Keyboard() noexcept;
		Keyboard(Keyboard const&) = delete;
		Keyboard& operator=(Keyboard const&) = delete;
		Keyboard(Keyboard&&) = delete;
		Keyboard& operator=(Keyboard&&) = delete;

		/// The next key press, if one is waiting.
		std::optional<Key> read() const noexcept;

	private:
		bool m_active; ///< keys are read (POSIX: the input is a terminal in raw mode)
	};
} // namespace psal::sim

#endif // PSAL_SIM_KEYBOARD_h
