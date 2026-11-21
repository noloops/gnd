// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_STATUS_h
#define GND_STATUS_h

#include "gnd/GndAsserts.h"

#include "config/ErrorId.h"

namespace gnd {

	/// Replacement for exceptions. Always passed as the first parameter by non-const reference.
	///
	/// ## Required guard
	///
	/// Every function that takes a Status& parameter must begin with:
	///
	///     if (status.hasError()) { return; }
	///
	/// This is a convention enforced by code review only - no compiler or tool checks it.
	/// Without the guard, the function body executes even though a prior step already failed.
	/// setError() silently ignores subsequent calls (the first error stays latched), so a
	/// missing guard does not corrupt the error state, but it may trigger side effects
	/// (hardware access, timers, output) in a situation where an error was already present.
	///
	/// ## Usage
	///
	///     void readSensor(Status& status, std::uint16_t& value) {
	///         if (status.hasError()) { return; }          // guard
	///         ...
	///         if (timeout) { status.setError(config::ErrorId::SensorTimeout); return; }
	///         value = raw;
	///     }
	///
	///     // Outermost caller collects and checks once:
	///     Status status {};
	///     readSensor(status, value);
	///     filter(status, value);        // guard returns immediately if readSensor failed
	///     if (status.ackError() != config::ErrorId::None) { ... }
	///
	/// Every Status object must be acknowledged with ackError() before destruction
	/// (even without an error); the destructor asserts otherwise.
	class Status final {
	public:
		Status() noexcept = default;

		~Status() {
			gnd_status_assert(m_checked, m_errorId);
		}

		/// Sets an error. If an error is already set, the status remains unchanged (the first error
		/// stays latched). config::ErrorId::None becomes config::ErrorId::Unknown.
		void setError(config::ErrorId const errorId) noexcept {
			if (!hasError()) {
				m_errorId = (errorId == config::ErrorId::None) ? config::ErrorId::Unknown : errorId;
				m_checked = false;
			}
		}

		/// Clears the error. The status must then be checked again with ackError().
		void clearError() noexcept {
			m_errorId = config::ErrorId::None;
			m_checked = false;
		}

		/// Checks for an error without marking the status as checked. Used as the guard:
		///     if (status.hasError()) { return; }
		/// hasError() alone does not satisfy the check obligation; ackError() must still be called.
		[[nodiscard]] bool hasError() const noexcept {
			return m_errorId != config::ErrorId::None;
		}

		/// Returns the error and marks the status as checked.
		[[nodiscard]] config::ErrorId ackError() noexcept {
			m_checked = true;
			return m_errorId;
		}

		// Not copyable or movable.
		Status(Status const&)            = delete;
		Status& operator=(Status const&) = delete;
		Status(Status&&)                 = delete;
		Status& operator=(Status&&)      = delete;

	private:
		config::ErrorId m_errorId {config::ErrorId::None};
		bool m_checked {false};
	};
} // namespace gnd

#endif // GND_STATUS_h
