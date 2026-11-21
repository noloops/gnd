// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_MODULES_SENSORMODULE_h
#define APP_MODULES_SENSORMODULE_h

#include <array>
#include <cstddef>
#include <cstdint>

#include "gnd/timer/Tick.h"
#include "gnd/timer/TimeoutManager.h"
#include "gnd/timer/Timer.h"

#include "app/AppAsserts.h"
#include "app/bus/I2c1Bus.h"
#include "app/messages/AppMsgs.h"
#include "app/modules/ModuleBase.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace app {

	/// Base class of the sensor modules on I2c1Bus (high-priority context): periodic measurement that can be switched
	/// on and off, bus reservation, error handling. The sensor module only implements the two hooks:
	///
	/// - handleInit(): identify and configure the sensor; runs before the first measurement, after switching on and
	///   after every error
	/// - handleRead(): one measurement, including the report of the values
	///
	/// A hook is a small state machine with its own local states. The base calls it with state == kStateIdle to start
	/// the phase; the hook writes back the next state, kStateIdle when the phase is complete. Before each call the
	/// base sets delayMs to 0. In each call the hook may
	/// - start at most one transfer with writeRead(), write() or read(): the base waits for I2c1Done and calls the
	///   hook again with the new state (on a bus error it reports the fault without calling the hook)
	/// - request a pause with delayMs > 0 (after the transfer, if there is one): the base releases the bus during the
	///   pause and requests it again afterwards, e.g. while a sensor works on a command
	/// - report an error by returning it: the base releases the bus, reports SensorFailed and initializes again with
	///   the next measurement (always, built in)
	///
	/// After handleInit() completes, handleRead() follows in the same reservation. Wrong use of a hook (unknown
	/// state, second transfer, error together with a transfer, pause with kStateIdle) asserts.
	class SensorModule : private ModuleBase {
	public:
		static constexpr std::uint16_t kMinIntervalMs {50U};
		static constexpr std::uint16_t kMaxIntervalMs {1000U};

		/// Switches the measurement on with the default interval.
		void start() noexcept;

		void handleMsg(messages::SetMeasurementEnabled const& msg) noexcept;
		void handleMsg(messages::SetMeasurementInterval const& msg) noexcept;
		void handleTimeout(gnd::timer::TimerId timerId) noexcept;
		void handleSignal(config::SignalId signal) noexcept;

		[[nodiscard]] bool isEnabled() const noexcept {
			return m_enabled;
		}

		/// true after handleInit() has completed, until the next error or switching on.
		[[nodiscard]] bool isConfigured() const noexcept {
			return m_configured;
		}

		[[nodiscard]] std::uint16_t intervalMs() const noexcept {
			return m_intervalMs;
		}

	protected:
		// Start and end state of both hooks; the other states are local to each hook.
		static constexpr std::uint16_t kStateIdle {0U};

		struct Config final {
			config::ModuleId moduleId;
			messages::Sensor sensor;          // reported in MeasurementChanged and SensorFailed
			std::uint16_t defaultIntervalMs;
		};

		SensorModule(Config const& config, gnd::timer::TimeoutManager& timeoutManager, I2c1Bus& bus) noexcept;
		~SensorModule() noexcept;

		// Transfers for the hooks (handleInit and handleRead); at most one transfer per hook-call.
		// The buffers must remain valid until the next call of the hook; rx must not be read before.
		template <std::size_t kTxLength, std::size_t kRxLength>
		void writeRead(std::uint8_t const address, std::array<std::uint8_t, kTxLength> const& tx,
		               std::array<std::uint8_t, kRxLength>& rx) noexcept {
			beginTransfer();
			m_bus.writeRead(moduleId(), address, tx, rx);
		}

		template <std::size_t kTxLength>
		void write(std::uint8_t const address, std::array<std::uint8_t, kTxLength> const& tx) noexcept {
			beginTransfer();
			m_bus.write(moduleId(), address, tx);
		}

		template <std::size_t kRxLength>
		void read(std::uint8_t const address, std::array<std::uint8_t, kRxLength>& rx) noexcept {
			beginTransfer();
			m_bus.read(moduleId(), address, rx);
		}

		/// No temporaries: the transfer runs after the call has returned.
		template <std::size_t kTxLength, std::size_t kRxLength>
		void writeRead(std::uint8_t address, std::array<std::uint8_t, kTxLength> const&& tx,
		               std::array<std::uint8_t, kRxLength>& rx) = delete;
		template <std::size_t kTxLength>
		void write(std::uint8_t address, std::array<std::uint8_t, kTxLength> const&& tx) = delete;

	private:
		/// Where the base is in a sequence. Idle and Pausing: the bus is neither requested nor owned.
		enum class Sequence : std::uint8_t {
			Idle,
			WaitingForBus,
			TransferRunning,
			Pausing
		};

		using MeasureTimer = gnd::timer::Timer<1U>;
		using PauseTimer = gnd::timer::Timer<2U>;

		// Hooks, overridden by the concrete module and called only by the base (non-virtual interface).
		/// @return messages::SensorFault::None, or the error (the base then initializes again)
		virtual messages::SensorFault handleInit(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept = 0;
		virtual messages::SensorFault handleRead(std::uint16_t& state, gnd::timer::Tick& delayMs) noexcept = 0;

		void beginTransfer() noexcept;
		void run() noexcept;
		[[nodiscard]] bool advance() noexcept;
		void onTransferDone() noexcept;
		void fail(messages::SensorFault fault) noexcept;
		void endSequence() noexcept;
		void reportSettings() noexcept;

		I2c1Bus& m_bus;
		messages::Sensor const m_sensor;
		MeasureTimer m_measureTimer {};
		PauseTimer m_pauseTimer {};
		gnd::timer::Tick m_pauseMs {0U}; // pause requested by the last call of the hook
		std::uint16_t m_intervalMs;
		std::uint16_t m_state {kStateIdle};  // state of the running hook
		Sequence m_sequence {Sequence::Idle};
		bool m_initializing {false};         // the running hook is handleInit()
		bool m_transferStarted {false};      // the current call of the hook has started a transfer
		bool m_enabled {false};
		bool m_configured {false};
	};
} // namespace app

#endif // APP_MODULES_SENSORMODULE_h
