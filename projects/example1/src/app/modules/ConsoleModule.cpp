// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/ConsoleModule.h"

#include <array>

#include "minerva/Dispatcher.h"

#include "psal/HighPrioLock.h"
#include "psal/SerialPort.h"

#include "app/AppAsserts.h"
#include "app/modules/LedModule.h"
#include "app/modules/TextBuffer.h"

#include "config/ModuleId.h"

namespace app {

	void ConsoleModule::start() noexcept {
		psal::SerialPort::write("\r\ngnd example1\r\n");
		printHelp();
	}

	void ConsoleModule::handleMsg(minerva::SerialRx const& msg) noexcept {
		switch (static_cast<char>(msg.data)) {
			case kFastCommand:
				requestInterval(LedModule::kFastIntervalMs);
				break;
			case kSlowCommand:
				requestInterval(LedModule::kSlowIntervalMs);
				break;
			case kHelpCommand:
				printHelp();
				break;
			case kGoodCommand: {
				psal::HighPrioLock const lock {};
				printWithHighPrioText(kGoodCommand);
				break; // the high-priority text follows when the lock ends
			}
			case kBadCommand:
				printWithHighPrioText(kBadCommand);
				break;
			default:
				// Unknown characters (including CR/LF) are ignored.
				break;
		}
	}

	void ConsoleModule::handleMsg(messages::BlinkIntervalChanged const& msg) noexcept {
		TextBuffer line {};
		static_cast<void>(line.append("LED interval: ").appendDecimal(msg.intervalMs).append(" ms\r\n"));
		psal::SerialPort::write(line.text());
	}

	void ConsoleModule::printHelp() noexcept {
		psal::SerialPort::write("f: fast, s: slow, g/b: high-prio text with/without HighPrioLock, ?: help, "
		                       "button: toggle fast/slow\r\n");
	}

	void ConsoleModule::printWithHighPrioText(char const command) noexcept {
		std::array<char, 4U> const prefix {command, ':', ' ', '\0'};
		psal::SerialPort::write(prefix.data());
		psal::SerialPort::write("low-prio line, first half ... ");
		minerva::Dispatcher::sendMsg<config::ModuleId::HighPrioTextModule>(messages::PrintHighPrioText {});
		psal::SerialPort::write("second half\r\n");
	}

	void ConsoleModule::requestInterval(std::uint16_t const intervalMs) noexcept {
		minerva::Dispatcher::sendMsg<config::ModuleId::LedModule>(messages::SetBlinkInterval {intervalMs});
	}
} // namespace app
