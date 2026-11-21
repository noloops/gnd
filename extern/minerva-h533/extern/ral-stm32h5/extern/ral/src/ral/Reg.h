// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef RAL_REG_H
#define RAL_REG_H

#include <cstdint>
#include <type_traits>

namespace ral {

	namespace detail {

		// True for an enum class with the underlying type std::uint32_t (all registers of the STM32 are 32 bits).
		// The underlying type is only asked for when E is an enum. A plain enum (implicitly convertible to an
		// integer) is rejected: without a fixed type its underlying type depends on the compiler, e.g. unsigned int,
		// which is std::uint32_t on the PC but not with arm-none-eabi (std::uint32_t is unsigned long there).
		template <typename E, bool = std::is_enum_v<E>>
		struct IsRegisterEnum : std::false_type {};

		template <typename E>
		struct IsRegisterEnum<E, true>
		    : std::bool_constant<std::is_same_v<std::underlying_type_t<E>, std::uint32_t> &&
		                         !std::is_convertible_v<E, std::uint32_t>> {};

		template <typename E>
		constexpr bool isRegisterEnum = IsRegisterEnum<E>::value;

	} // namespace detail

	/// One 32-bit register: only the value, tagged with the enum type E of its fields. value is not volatile;
	/// registers are accessed through a pointer to volatile (e.g. volatile Usart*), which makes every access
	/// volatile. Knows nothing about addresses and helpers.
	template <typename E>
	struct Reg final {
		static_assert(detail::isRegisterEnum<E>, "E must be an enum class ... : std::uint32_t");

		std::uint32_t value;

		/// Also through a pointer to volatile: usart->CR1 = bits.reg(); is one write access.
		/// Returns void, so a = b = c is not possible.
		void operator=(Reg const& other) volatile noexcept { value = other.value; }
	};

	/// The address of a register as a number, e.g. for the peripheral address of a DMA transfer:
	/// ral::addressOf(m_usart.DR). The register is reached through its block, which the driver configures;
	/// the address is never written down separately. Not constexpr (a cast from a pointer to an integer).
	template <typename E>
	std::uintptr_t addressOf(Reg<E> const volatile& reg) noexcept {
		return reinterpret_cast<std::uintptr_t>(&reg); // MISRA deviation: address of a register for DMA
	}

} // namespace ral

#endif // RAL_REG_H
