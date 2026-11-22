// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Keyboard of the console simulation. Windows: console functions of the C runtime (conio), function keys as two
// codes. POSIX: terminal in raw mode (termios), function keys as escape sequences of the terminal.

#include "psal/Keyboard.h"

#include <array>
#include <cstddef>

#ifdef _WIN32
#include <conio.h>
#else
#include <csignal>
#include <cstdio>

#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace {
	using psal::sim::Key;

	constexpr int kEscape {27};
	constexpr Key kEscapeKey {Key::Type::Escape, '\0', 0U};
	constexpr Key kOtherKey {Key::Type::Other, '\0', 0U};

	Key characterKey(char const character) noexcept {
		return Key {Key::Type::Character, character, 0U};
	}

	/// number: 1 = F1 .. 12 = F12
	Key functionKey(int const number) noexcept {
		return Key {Key::Type::Function, '\0', static_cast<std::uint8_t>(number)};
	}

#ifdef _WIN32
	/// key: first code of _getch(); function and arrow keys deliver a second code.
	Key decode(int const key) noexcept {
		constexpr int kFunctionKeyPrefix {0};    // first code of F1 .. F10
		constexpr int kExtendedKeyPrefix {0xE0}; // first code of F11, F12, arrow keys etc.
		if ((key == kFunctionKeyPrefix) || (key == kExtendedKeyPrefix)) {
			int const code {_getch()};
			constexpr int kF1 {59};   // second codes
			constexpr int kF10 {68};
			constexpr int kF11 {133};
			constexpr int kF12 {134};
			if ((key == kFunctionKeyPrefix) && (code >= kF1) && (code <= kF10)) {
				return functionKey((code - kF1) + 1);
			}
			if ((key == kExtendedKeyPrefix) && ((code == kF11) || (code == kF12))) {
				return functionKey((code - kF11) + 11);
			}
			return kOtherKey;
		}
		if (key == kEscape) {
			return kEscapeKey;
		}
		return characterKey(static_cast<char>(key));
	}
#else
	// Time that the rest of an escape sequence may take after Esc; an Esc without anything after it is the key Esc.
	constexpr int kSequenceTimeoutMs {20};

	termios g_original {}; // settings of the terminal before the Keyboard

	/// Ctrl+C and termination: restore the terminal (tcsetattr is async-signal-safe), then end as without handler.
	void onSignal(int const signal) {
		static_cast<void>(tcsetattr(STDIN_FILENO, TCSANOW, &g_original));
		static_cast<void>(std::signal(signal, SIG_DFL));
		static_cast<void>(std::raise(signal));
	}

	constexpr std::array<int, 3U> kSignals {SIGINT, SIGTERM, SIGHUP};

	/// One byte of the input (0 .. 255), waits up to timeoutMs for it (0: does not wait).
	std::optional<int> readByte(int const timeoutMs) noexcept {
		pollfd input {STDIN_FILENO, POLLIN, 0};
		if (poll(&input, 1U, timeoutMs) <= 0) {
			return std::nullopt;
		}
		unsigned char byte {0U};
		if (::read(STDIN_FILENO, &byte, 1U) != 1) {
			return std::nullopt;
		}
		return static_cast<int>(byte);
	}

	/// ESC [ <number> ~ (VT220, also xterm for F5 .. F12): F1 = 11 .. F12 = 24, with gaps.
	Key tildeFunctionKey(int const number) noexcept {
		constexpr std::array<int, 12U> kNumbers {11, 12, 13, 14, 15, 17, 18, 19, 20, 21, 23, 24};
		for (std::size_t index {0U}; index < kNumbers.size(); ++index) {
			if (kNumbers[index] == number) {
				return functionKey(static_cast<int>(index) + 1);
			}
		}
		return kOtherKey;
	}

	/// The rest of a control sequence after ESC [: parameter bytes, intermediate bytes, final byte.
	Key decodeControlSequence() noexcept {
		std::optional<int> byte {readByte(kSequenceTimeoutMs)};
		if (byte == '[') { // Linux console: ESC [ [ A = F1 .. ESC [ [ E = F5
			std::optional<int> const final {readByte(kSequenceTimeoutMs)};
			if (final.has_value() && (*final >= 'A') && (*final <= 'E')) {
				return functionKey((*final - 'A') + 1);
			}
			return kOtherKey;
		}
		constexpr int kMaxNumber {1000};
		int number {0}; // first parameter; further ones (modifier keys) are ignored
		bool inFirstParameter {true};
		while (byte.has_value() && (*byte >= 0x30) && (*byte <= 0x3F)) {
			if (*byte == ';') {
				inFirstParameter = false;
			} else if (inFirstParameter && (*byte >= '0') && (*byte <= '9') && (number < kMaxNumber)) {
				number = (number * 10) + (*byte - '0');
			} else {
				// other parameter bytes do not occur in the keys read here
			}
			byte = readByte(kSequenceTimeoutMs);
		}
		while (byte.has_value() && (*byte >= 0x20) && (*byte <= 0x2F)) {
			byte = readByte(kSequenceTimeoutMs);
		}
		if (!byte.has_value()) {
			return kOtherKey;
		}
		if ((*byte >= 'P') && (*byte <= 'S')) { // xterm with modifier keys: ESC [ 1 ; 2 P = Shift+F1
			return functionKey((*byte - 'P') + 1);
		}
		if (*byte == '~') {
			return tildeFunctionKey(number);
		}
		return kOtherKey;
	}

	/// The rest of an escape sequence after ESC.
	Key decodeEscape() noexcept {
		std::optional<int> const next {readByte(kSequenceTimeoutMs)};
		if (!next.has_value()) {
			return kEscapeKey;
		}
		if (*next == 'O') { // xterm: ESC O P = F1 .. ESC O S = F4
			std::optional<int> const final {readByte(kSequenceTimeoutMs)};
			if (final.has_value() && (*final >= 'P') && (*final <= 'S')) {
				return functionKey((*final - 'P') + 1);
			}
			return kOtherKey;
		}
		if (*next == '[') {
			return decodeControlSequence();
		}
		return kOtherKey; // Alt + key
	}
#endif
} // namespace

namespace psal::sim {

#ifdef _WIN32
	Keyboard::Keyboard() noexcept : m_active {true} {}

	Keyboard::~Keyboard() noexcept = default;

	std::optional<Key> Keyboard::read() const noexcept {
		if (!m_active || (_kbhit() == 0)) {
			return std::nullopt;
		}
		return decode(_getch());
	}
#else
	Keyboard::Keyboard() noexcept : m_active {false} {
		if ((isatty(STDIN_FILENO) == 0) || (tcgetattr(STDIN_FILENO, &g_original) != 0)) {
			static_cast<void>(std::fputs("keyboard: the input is not a terminal, keys are not read\n", stderr));
			return;
		}
		termios raw {g_original};
		raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO); // no line buffering, no echo; Ctrl+C stays a signal
		raw.c_iflag &= ~static_cast<tcflag_t>(ICRNL);         // Enter stays CR, as a terminal sends it on a line
		raw.c_cc[VMIN] = 1U;
		raw.c_cc[VTIME] = 0U;
		for (int const signal : kSignals) {
			static_cast<void>(std::signal(signal, onSignal));
		}
		m_active = (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0);
	}

	Keyboard::~Keyboard() noexcept {
		if (m_active) {
			static_cast<void>(tcsetattr(STDIN_FILENO, TCSANOW, &g_original));
			for (int const signal : kSignals) {
				static_cast<void>(std::signal(signal, SIG_DFL));
			}
		}
	}

	std::optional<Key> Keyboard::read() const noexcept {
		if (!m_active) {
			return std::nullopt;
		}
		std::optional<int> const byte {readByte(0)};
		if (!byte.has_value()) {
			return std::nullopt;
		}
		if (*byte == kEscape) {
			return decodeEscape();
		}
		return characterKey(static_cast<char>(*byte));
	}
#endif
} // namespace psal::sim
