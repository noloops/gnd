// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_INTERNAL_COPYBYTES_h
#define GND_INTERNAL_COPYBYTES_h

#include <cstddef>
#include <cstring>

namespace gnd::buffer {
	class MessageBuffer;
} // namespace gnd::buffer

namespace gnd {
	struct RawMsg;

	template <typename TMsg, typename THandler>
	void dispatch(RawMsg const& rawMsg, THandler& handler) noexcept;
} // namespace gnd

namespace gnd::internal {

	/// Only place in gnd where std::memcpy is used.
	/// Deviation DEV-001, see docs/misra-deviations.md.
	///
	/// Static class with a private method: only users declared as friends are allowed to copy.
	/// A new user requires a change here and therefore a review of DEV-001.
	class CopyBytes final {
	private:
		/// Preconditions (ensured by the caller):
		/// - pDestination and pSource point to at least size bytes
		/// - the regions do not overlap
		/// - typed objects are trivially copyable and standard-layout (static_assert at the call site)
		static inline void copyBytes(void* const pDestination, void const* const pSource,
		                             std::size_t const size) noexcept {
			static_cast<void>(std::memcpy(pDestination, pSource, size)); // DEV-001
		}

		friend class ::gnd::buffer::MessageBuffer;

		template <typename TMsg, typename THandler>
		friend void ::gnd::dispatch(RawMsg const& rawMsg, THandler& handler) noexcept;
	};
} // namespace gnd::internal

#endif // GND_INTERNAL_COPYBYTES_h
