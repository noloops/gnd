#ifndef CONFIG_MODULEID_h
#define CONFIG_MODULEID_h

#include <cstdint>

namespace config {
	/// Receivers of messages.
	enum class ModuleId : std::uint16_t {
		Controller = 1U,
		Logger = 2U
	};
} // namespace config

#endif // CONFIG_MODULEID_h
