// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef MINERVA_DRV_EXTIINPUT_h
#define MINERVA_DRV_EXTIINPUT_h

#include <cstdint>

#include "config/ModuleId.h"
#include "minerva/Dispatcher.h"
#include "minerva/DriverMsgs.h"

#include "periph/exti/Exti.h"
#include "periph/gpio/Gpio.h"

namespace minerva::drv {

	/// Digital input with interrupts on both edges (EXTI), e.g. a button.
	/// On each edge, minerva::InputChanged is sent (unfiltered, without debouncing).
	/// The receiver is set by ExtiInputFor; instances are created as ExtiInputFor<...>.
	/// The caller must enable the GPIO port clock, select the port of the EXTI line in EXTICR (the pin is known
	/// there at compile time, e.g. EXTICR4.EXTI13 for PC13) and enable the NVIC interrupt.
	class ExtiInput {
	public:
		struct Config final {
			volatile stm32::gpio::Gpio& port; // e.g. board::gpioc()
			std::uint32_t pin;                 // 0 to 15, also the EXTI line
			std::uint8_t inputIndex;           // reported in InputChanged::inputIndex
		};

		ExtiInput(volatile stm32::exti::Exti& exti, Config const& config) noexcept : m_exti {exti}, m_config {config} {}

		void init() noexcept;

		/// Call from the EXTI interrupt.
		void onInterrupt() noexcept;

		[[nodiscard]] bool isActive() const noexcept;

		// Not copyable or movable.
		ExtiInput(ExtiInput const&)            = delete;
		ExtiInput& operator=(ExtiInput const&) = delete;
		ExtiInput(ExtiInput&&)                 = delete;
		ExtiInput& operator=(ExtiInput&&)      = delete;

	protected:
		~ExtiInput() = default;

		/// Sends msg to the receiver; implemented by ExtiInputFor.
		virtual void sendMsg(minerva::InputChanged const& msg) noexcept = 0;

	private:
		void clearFlags() noexcept;

		volatile stm32::exti::Exti& m_exti;
		Config const m_config;
	};

	/// ExtiInput that sends to kReceiver; checks at compile time that kReceiver handles the messages.
	template <config::ModuleId kReceiver>
	class ExtiInputFor final : public ExtiInput {
	public:
		using ExtiInput::ExtiInput;

	protected:
		void sendMsg(minerva::InputChanged const& msg) noexcept final {
			minerva::Dispatcher::sendMsg<kReceiver>(msg);
		}
	};
} // namespace minerva::drv

#endif // MINERVA_DRV_EXTIINPUT_h
