// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef GND_CRITICALSECTION_h
#define GND_CRITICALSECTION_h

namespace gnd {

	/// Locks all contexts that access the same data for the lifetime of the object (typically interrupts).
	///
	/// Constructor and destructor are defined by the application (link-time polymorphism), e.g. in
	/// CriticalSection.cpp of the application or the tests. The class intentionally has no members so that nothing
	/// platform-specific ends up in the framework; any state lives statically in the implementation.
	///
	/// Requirements for the implementation:
	/// - nestable: only the final unlock restores the original state
	/// - acts as a compiler/memory barrier
	class CriticalSection final {
	public:
		CriticalSection() noexcept;
		~CriticalSection();

		// Not copyable or movable.
		CriticalSection(CriticalSection const&)            = delete;
		CriticalSection& operator=(CriticalSection const&) = delete;
		CriticalSection(CriticalSection&&)                 = delete;
		CriticalSection& operator=(CriticalSection&&)      = delete;
	};
} // namespace gnd

#endif // GND_CRITICALSECTION_h
