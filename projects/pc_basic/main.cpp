// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include <array>
#include <cstdint>
#include <cstdio>

#include "gnd/Dispatch.h"
#include "gnd/RawMsg.h"
#include "gnd/buffer/IdleManager.h"
#include "gnd/buffer/MessageBuffer.h"
#include "gnd/buffer/SignalBuffer.h"
#include "gnd/timer/TimeoutManager.h"

#include "Controller.h"
#include "Messages.h"
#include "SimulatedTick.h"

namespace {
	/// Application send interface (not part of gnd): creates the RawMsg with all
	/// checks and decides where it goes. Here: always into the provided buffer.
	template <config::ModuleId kReceiver, typename TMsg>
	[[nodiscard]] bool send(gnd::buffer::MessageBuffer& buffer, TMsg const& msg) {
		return buffer.push(gnd::makeRawMsg<kReceiver>(msg));
	}

	/// Simulates interrupts that send messages.
	void simulateInterrupts(gnd::buffer::MessageBuffer& buffer) {
		std::array<messages::TemperatureMeasured, 4U> const measurements {{
		    {2150, 0U},  // ok
		    {-1230, 1U}, // ok
		    {2200, 7U},  // invalid sensor
		    {20000, 0U}, // out of range
		}};
		for (messages::TemperatureMeasured const& measurement : measurements) {
			if (!send<config::ModuleId::Controller>(buffer, measurement)) {
				std::printf("ISR: buffer full, measurement dropped\n");
			}
		}
		if (!send<config::ModuleId::Controller>(buffer, messages::ButtonPressed {3U})) {
			std::printf("ISR: buffer full, button dropped\n");
		}
	}

	/// Consumer: switch on the TypeId in the application, dispatch per type.
	void processAll(gnd::buffer::MessageBuffer& buffer, Controller& controller) {
		gnd::RawMsg element {};
		while (buffer.peek(element)) {
			switch (element.typeId) {
				case gnd::TypeIdOf<messages::TemperatureMeasured>::kValue:
					gnd::dispatch<messages::TemperatureMeasured>(element, controller);
					break;
				case gnd::TypeIdOf<messages::ButtonPressed>::kValue:
					gnd::dispatch<messages::ButtonPressed>(element, controller);
					break;
				default:
					std::printf("main: unknown message %u\n", static_cast<unsigned>(element.typeId));
					break;
			}
			buffer.release();
		}
	}

	/// Simulates interrupts that write signals (without payload) into the signal buffer.
	void simulateSignalInterrupts(gnd::buffer::SignalBuffer& buffer) {
		if (!buffer.push(config::ModuleId::Controller, config::SignalId::Heartbeat)) {
			std::printf("ISR: signal buffer full\n");
		}
		if (!buffer.push(config::ModuleId::Controller, config::SignalId::StartMeasurement)) {
			std::printf("ISR: signal buffer full\n");
		}
	}

	/// Signal consumer: there is only one receiver here, so no switch on receiver.
	void processSignals(gnd::buffer::SignalBuffer& buffer, Controller& controller) {
		gnd::buffer::SignalElement element {};
		while (buffer.pop(element)) {
			controller.handleSignal(element.signal);
		}
	}

	/// Distributes expired timers to their receivers (part of the project-specific runtime).
	void processTimeouts(gnd::timer::TimeoutManager& timeoutManager, Controller& controller) {
		// Read the tick once; timers started by a handler in this loop are only processed in the next iteration.
		gnd::timer::Tick const now {gnd::timer::getTick()};
		gnd::timer::TimeoutElement element {};
		while (timeoutManager.nextTimeout(now, element)) {
			switch (element.receiver) {
				case config::ModuleId::Controller:
					gnd::dispatch(element, controller);
					break;
				default:
					break;
			}
		}
	}
} // namespace

int main() {
	// Storage and buffer are typically static side by side; the storage must outlive the buffer.
	// The IdleManager must outlive the buffers (here: unused, pc_basic never sleeps).
	gnd::buffer::IdleManager idleManager {};
	static std::array<std::uint8_t, 80U> storage {};
	gnd::buffer::MessageBuffer buffer {storage, idleManager};
	static std::array<gnd::buffer::SignalElement, 8U> signalStorage {};
	gnd::buffer::SignalBuffer signalBuffer {signalStorage, idleManager};
	gnd::timer::TimeoutManager timeoutManager {};
	Controller controller {timeoutManager};

	simulateInterrupts(buffer);
	processAll(buffer, controller);
	// Highest fill level so far: shows whether the buffer is sized correctly (> capacity: overflow).
	std::printf("main: buffer peak %zu of %zu bytes\n", buffer.takePeak(), buffer.capacity());

	simulateSignalInterrupts(signalBuffer);
	processSignals(signalBuffer, controller);

	// Runtime: simulate 600 ms, distribute timeouts
	constexpr std::uint32_t kSimulatedMilliseconds {600U};
	for (std::uint32_t ms {0U}; ms < kSimulatedMilliseconds; ++ms) {
		simulation::advanceTick(1U);
		processTimeouts(timeoutManager, controller);
	}
	return 0;
}
