#ifndef CONFIG_SCOPEID_h
#define CONFIG_SCOPEID_h

#include <cstdint>

namespace config {
	enum class ScopeId : std::uint32_t {
		GndScope = 0U,
		GndDispatcherScope = 1U,
		GndStatusScope = 2U
	};
} // namespace config

#endif // CONFIG_SCOPEID_h
