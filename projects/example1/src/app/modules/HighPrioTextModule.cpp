#include "app/modules/HighPrioTextModule.h"

#include "psal/SerialPort.h"

namespace app {

	void HighPrioTextModule::handleMsg(messages::PrintHighPrioText const& msg) noexcept {
		static_cast<void>(msg); // the message carries no data
		psal::SerialPort::write(kText);
	}
} // namespace app
