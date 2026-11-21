// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef CONFIG_TYPEIDS_h
#define CONFIG_TYPEIDS_h

#include <type_traits>

#include "config/ModuleId.h"
#include "gnd/TypeId.h"

namespace messages {
	struct TemperatureMeasured;
	struct ButtonPressed;
} // namespace messages

namespace gnd {
	template <>
	struct TypeIdOf<messages::TemperatureMeasured> final {
		static constexpr TypeId kValue {1U};
	};
	template <>
	struct TypeIdOf<messages::ButtonPressed> final {
		static constexpr TypeId kValue {2U};
	};
} // namespace gnd

namespace config {
	/// True if the module kReceiver handles TMsg; checked by gnd::makeRawMsg<kReceiver>().
	template <ModuleId kReceiver, typename TMsg>
	struct Accepts final : std::false_type {};
	template <>
	struct Accepts<ModuleId::Controller, messages::TemperatureMeasured> final : std::true_type {};
	template <>
	struct Accepts<ModuleId::Controller, messages::ButtonPressed> final : std::true_type {};
} // namespace config

#endif // CONFIG_TYPEIDS_h
