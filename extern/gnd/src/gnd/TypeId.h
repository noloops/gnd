// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_TYPEID_h
#define GND_TYPEID_h

#include <cstdint>

namespace gnd {

	/// Identifier of a type. Opaque enum (like std::byte): values are assigned by list-initialization,
	/// e.g. TypeId {12U}; there are no enumerators.
	enum class TypeId : std::uint16_t {
	};

	/// Registration of a type. The application specializes this template:
	///
	///     namespace gnd {
	///         template <> struct TypeIdOf<messages::MessageA> final { static constexpr TypeId kValue {1U}; };
	///         template <> struct TypeIdOf<messages::MessageB> final { static constexpr TypeId kValue {2U}; };
	///     }
	///
	/// Uniqueness of the IDs is NOT checked automatically. Therefore, review strictly:
	/// - All types are registered in exactly ONE place (config/TypeIds.h).
	/// - IDs are assigned in ascending order, each ID exactly once.
	/// - ID 0 is reserved (TypeId {} = no ID); push() and dispatch() reject it via static_assert.
	///
	/// Unregistered types cause a compile error.
	template <typename T>
	struct TypeIdOf;
} // namespace gnd

#endif // GND_TYPEID_h
