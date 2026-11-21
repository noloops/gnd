// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_TEXTBUFFER_h
#define APP_MODULES_TEXTBUFFER_h

#include <array>
#include <cstddef>
#include <cstdint>

namespace app {

	/// Small buffer for a line of text, without printf (MISRA C++:2023 Rule 30.0.1 forbids <cstdio>).
	/// If the buffer is full, the rest is truncated; the text always remains null-terminated.
	class TextBuffer final {
	public:
		static constexpr std::size_t kCapacity {96U}; // enough for the longest line (LSM6DSV16X values)

		TextBuffer& append(char const* const pText) noexcept {
			char const* pChar {pText};
			while (*pChar != '\0') {
				append(*pChar);
				++pChar;
			}
			return *this;
		}

		TextBuffer& append(char const character) noexcept {
			if (m_length < (kCapacity - 1U)) {
				m_text[m_length] = character;
				++m_length;
				m_text[m_length] = '\0';
			}
			return *this;
		}

		TextBuffer& appendDecimal(std::uint32_t const value) noexcept {
			constexpr std::uint32_t kBase {10U};
			std::array<char, 10U> digits {}; // 2^32 - 1 has 10 digits
			std::uint32_t rest {value};
			digits[0U] = static_cast<char>('0' + static_cast<char>(rest % kBase)); // at least one digit
			rest /= kBase;
			std::size_t count {1U};
			while (rest != 0U) {
				digits[count] = static_cast<char>('0' + static_cast<char>(rest % kBase));
				rest /= kBase;
				++count;
			}
			while (count > 0U) {
				--count;
				append(digits[count]);
			}
			return *this;
		}

		/// Appends a value with a leading '-' if it is negative.
		TextBuffer& appendSignedDecimal(std::int32_t const value) noexcept {
			if (value < 0) {
				append('-');
				// -(value + 1) + 1: no overflow, also for the smallest value
				return appendDecimal(static_cast<std::uint32_t>(-(value + 1)) + 1U);
			}
			return appendDecimal(static_cast<std::uint32_t>(value));
		}

		[[nodiscard]] char const* text() const noexcept {
			return m_text.data();
		}

		[[nodiscard]] std::size_t length() const noexcept {
			return m_length;
		}

	private:
		std::array<char, kCapacity> m_text {};
		std::size_t m_length {0U};
	};
} // namespace app

#endif // APP_MODULES_TEXTBUFFER_h
