// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_BUFFERUSAGESOURCE_h
#define APP_MODULES_BUFFERUSAGESOURCE_h

#include <cstddef>

namespace app {

	/// Fill level of one buffer: the ratio peak / capacity is what counts, the units differ per buffer.
	struct BufferUsage final {
		std::size_t peak;     // highest fill level since the last query; capacity + 1 after an overflow
		std::size_t capacity;
	};

	/// The buffers of both contexts.
	struct BufferUsages final {
		BufferUsage highPrioMessages; // bytes, including the internal header and padding
		BufferUsage highPrioSignals;  // signals
		BufferUsage lowPrioMessages;  // bytes, including the internal header and padding
	};

	/// Provides the buffer usage to ConsoleModule (implemented by Application, which owns the buffers).
	class BufferUsageSource {
	public:
		/// Peaks since the last call; each buffer then starts a new measurement. Allowed from any context.
		virtual void takeBufferUsages(BufferUsages& usages) noexcept = 0;

		// Not copyable or movable.
		BufferUsageSource(BufferUsageSource const&)            = delete;
		BufferUsageSource& operator=(BufferUsageSource const&) = delete;
		BufferUsageSource(BufferUsageSource&&)                 = delete;
		BufferUsageSource& operator=(BufferUsageSource&&)      = delete;

	protected:
		BufferUsageSource() noexcept = default;
		~BufferUsageSource()         = default; // never deleted through the interface
	};
} // namespace app

#endif // APP_MODULES_BUFFERUSAGESOURCE_h
