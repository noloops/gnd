// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_INTERNAL_ASSERTHANDLER_h
#define GND_INTERNAL_ASSERTHANDLER_h

#include <cstdint>
#include <type_traits>

#include "config/ScopeId.h"

namespace gnd::internal {

	/// Defined by the application (link-time hook) and must not return.
	[[noreturn]] void core_assert_hook(config::ScopeId scopeId, std::uint32_t arg) noexcept;

	/// Assert with one 32-bit enum as the argument (e.g. config::ErrorId).
	template <typename T>
	void core_assert(bool const condition, config::ScopeId const scopeId, T const arg) noexcept {
		static_assert(std::is_enum_v<T>, "arg must be an enum");
		static_assert(std::is_unsigned_v<std::underlying_type_t<T>>, "arg must have an unsigned underlying type");
		static_assert(sizeof(T) == sizeof(std::uint32_t), "arg must be 32 bit");
		if (!condition) {
			core_assert_hook(scopeId, static_cast<std::uint32_t>(arg));
		}
	}

	/// Assert with two 16-bit enums as arguments (e.g. config::ModuleId and TypeId).
	/// arg1 occupies the upper 16 bits, arg2 the lower 16 bits.
	template <typename T1, typename T2>
	void core_assert(bool const condition, config::ScopeId const scopeId, T1 const arg1, T2 const arg2) noexcept {
		static_assert(std::is_enum_v<T1>, "arg1 must be an enum");
		static_assert(std::is_enum_v<T2>, "arg2 must be an enum");
		static_assert(std::is_unsigned_v<std::underlying_type_t<T1>>, "arg1 must have an unsigned underlying type");
		static_assert(std::is_unsigned_v<std::underlying_type_t<T2>>, "arg2 must have an unsigned underlying type");
		static_assert(sizeof(T1) == sizeof(std::uint16_t), "arg1 must be 16 bit");
		static_assert(sizeof(T2) == sizeof(std::uint16_t), "arg2 must be 16 bit");
		if (!condition) {
			constexpr std::uint32_t kBitShift {16U};
			std::uint32_t const high {static_cast<std::uint32_t>(arg1) << kBitShift};
			std::uint32_t const low {static_cast<std::uint32_t>(arg2)};
			core_assert_hook(scopeId, high | low);
		}
	}
} // namespace gnd::internal

#endif // GND_INTERNAL_ASSERTHANDLER_h
