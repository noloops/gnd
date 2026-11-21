// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef RAL_ERRORS_H
#define RAL_ERRORS_H

#include <cstdint>

namespace ral {

	/// The asserts of ral at run time. 32 bits, unsigned: the hook can pass the value on as it is, e.g. to an
	/// assert handler of the firmware with its own scope for ral. Everything else is checked at compile time
	/// (bit<>(), bits<>(), set<T, value>(), fieldArray<>(): static_assert).
	enum class RalAssertId : std::uint32_t {
		ValueOutOfRange = 1U, // set<T>(value), set(array, index, value): the value does not fit into the field
		IndexOutOfRange = 2U  // FieldArray: the index is not below the number of fields (e.g. GPIO pin above 15)
	};

	/// Hook for a failed assert at run time.
	///
	/// ral only declares it: the user of ral (the driver library or the application) defines it, otherwise
	/// linking fails. There is no default. It must not return.
	///
	/// Deliberately not constexpr: called in a constant expression (enum literal, constexpr variable), the call
	/// is a compile error that names this function, so a wrong field never reaches the run time.
	[[noreturn]] void ral_assert_failed(RalAssertId assertId) noexcept;

} // namespace ral

#endif // RAL_ERRORS_H
