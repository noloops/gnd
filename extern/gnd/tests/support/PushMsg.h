#ifndef TESTS_SUPPORT_PUSHMSG_h
#define TESTS_SUPPORT_PUSHMSG_h

#include "gnd/RawMsg.h"
#include "gnd/buffer/MessageBuffer.h"

#include "config/ModuleId.h"

namespace testsupport {
	/// Like an application's send interface: create a RawMsg and buffer it.
	/// msg is a named parameter here, so callers may also pass temporaries.
	template <config::ModuleId kReceiver, typename TMsg>
	[[nodiscard]] bool pushMsg(gnd::buffer::MessageBuffer& buffer, TMsg const& msg) {
		return buffer.push(gnd::makeRawMsg<kReceiver>(msg));
	}
} // namespace testsupport

#endif // TESTS_SUPPORT_PUSHMSG_h
