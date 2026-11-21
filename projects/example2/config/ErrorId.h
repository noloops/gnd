#ifndef CONFIG_ERRORID_h
#define CONFIG_ERRORID_h

#include <cstdint>

namespace config {
	/// Error codes for the status (strictly separate from the modules' assert IDs).
	enum class ErrorId : std::uint32_t {
		None    = 0U,
		Unknown = 1U
	};
} // namespace config

#endif // CONFIG_ERRORID_h
