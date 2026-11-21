// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_TYPEIDS_h
#define CONFIG_TYPEIDS_h

// Written by hand: the gnd tests do not use kojin.
// All message types in exactly one place, IDs in ascending order (see gnd/TypeId.h).

#include <type_traits>

#include "config/ModuleId.h"
#include "gnd/TypeId.h"

namespace testmsg {
	struct Msg1;
	struct Msg4;
	struct Msg5;
	struct Msg12;
	struct Msg24;
	struct Msg100;
} // namespace testmsg

namespace gnd {
	template <>
	struct TypeIdOf<testmsg::Msg1> final {
		static constexpr TypeId kValue {1U};
	};
	template <>
	struct TypeIdOf<testmsg::Msg4> final {
		static constexpr TypeId kValue {2U};
	};
	template <>
	struct TypeIdOf<testmsg::Msg5> final {
		static constexpr TypeId kValue {3U};
	};
	template <>
	struct TypeIdOf<testmsg::Msg12> final {
		static constexpr TypeId kValue {4U};
	};
	template <>
	struct TypeIdOf<testmsg::Msg24> final {
		static constexpr TypeId kValue {5U};
	};
	template <>
	struct TypeIdOf<testmsg::Msg100> final {
		static constexpr TypeId kValue {6U};
	};
} // namespace gnd

namespace config {
	/// True if the module kReceiver handles TMsg; checked by gnd::makeRawMsg<kReceiver>().
	template <ModuleId kReceiver, typename TMsg>
	struct Accepts final : std::false_type {};
	template <>
	struct Accepts<ModuleId::ModuleA, testmsg::Msg1> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleA, testmsg::Msg4> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleA, testmsg::Msg5> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleA, testmsg::Msg12> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleA, testmsg::Msg24> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleA, testmsg::Msg100> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleB, testmsg::Msg4> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleB, testmsg::Msg12> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::ModuleB, testmsg::Msg24> final : std::true_type {};
} // namespace config

#endif // CONFIG_TYPEIDS_h
