// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_RAWMSG_h
#define GND_RAWMSG_h

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "gnd/TypeId.h"

#include "config/ModuleId.h"
#include "config/TypeIds.h"

namespace gnd {

	// Largest message size (the size is carried as std::uint16_t).
	inline constexpr std::size_t kMaxRawMsgSize {0xFFFFU};

	/// Type-independent view of a message: receiver, TypeId, size, and a pointer to the data.
	///
	/// A RawMsg is only a view and must not outlive its source: for a message on the
	/// stack, at most until the end of the call; for a message in the buffer, until release().
	/// RawMsgs are passed by const& (push(), dispatch()); they are created only by makeRawMsg()
	/// and by the buffer (peek()).
	///
	/// ## pData access - always through dispatch<TMsg>(), never by direct cast
	///
	/// The buffer aligns message payloads to alignof(RecordHeader) = 2 bytes. A direct cast
	/// of pData to a typed pointer (e.g. static_cast<float const*>(pData)) would be undefined
	/// behaviour for any type with alignof > 2. dispatch<TMsg>() copies the payload via
	/// memcpy into a properly aligned stack instance and is therefore always correct.
	/// Under MISRA C++:2023, any reinterpret_cast or C-style cast of a void pointer is
	/// restricted, which provides additional protection against accidental direct access.
	struct RawMsg final {
		config::ModuleId receiver {};
		TypeId typeId {};
		std::uint16_t size {0U};
		void const* pData {nullptr}; // raw payload bytes; access only through dispatch<TMsg>()
	};

	/// Creates the RawMsg for a message and checks all requirements for the message type, including
	/// that kReceiver handles it (config::Accepts, config contract).
	/// The application uses this, for example, in its sending interface:
	///
	///     template <config::ModuleId kReceiver, typename TMsg>
	///     void send(TMsg const& msg) {
	///         gnd::RawMsg const rawMsg {gnd::makeRawMsg<kReceiver>(msg)};
	///         ...   // buffer (buffer.push(rawMsg)) or process directly (dispatch<TMsg>(rawMsg, handler))
	///     }
	template <config::ModuleId kReceiver, typename TMsg>
	inline RawMsg makeRawMsg(TMsg const& msg) noexcept {
		static_assert(std::is_trivially_copyable_v<TMsg>, "TMsg must be trivially copyable");
		static_assert(std::is_standard_layout_v<TMsg>, "TMsg must be standard layout");
		static_assert(TypeIdOf<TMsg>::kValue != TypeId {}, "type id 0 is reserved");
		static_assert(sizeof(TMsg) <= kMaxRawMsgSize, "message too large");
		static_assert(config::Accepts<kReceiver, TMsg>::value, "receiver does not handle this message type");
		return RawMsg {kReceiver, TypeIdOf<TMsg>::kValue, static_cast<std::uint16_t>(sizeof(TMsg)), &msg};
	}

	/// No RawMsg from temporaries: the view would be invalid after the expression.
	template <config::ModuleId kReceiver, typename TMsg>
	RawMsg makeRawMsg(TMsg const&& msg) = delete;
} // namespace gnd

#endif // GND_RAWMSG_h
