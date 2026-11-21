#ifndef CONFIG_MODULEID_h
#define CONFIG_MODULEID_h

#include <cstdint>

namespace config {
	/// gnd unit tests: receivers of messages, signals and timeouts.
	enum class ModuleId : std::uint16_t {
		None = 0U,

		ModuleA = 0x0001U,
		ModuleB = 0x0002U
	};
} // namespace config

#endif // CONFIG_MODULEID_h
