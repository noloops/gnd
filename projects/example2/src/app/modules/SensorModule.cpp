// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#include "app/modules/SensorModule.h"

#include "minerva/Dispatcher.h"

namespace app {

	SensorModule::SensorModule(Config const& config, gnd::timer::TimeoutManager& timeoutManager,
	                           I2c1Bus& bus) noexcept
	    : ModuleBase {config.moduleId, timeoutManager}, m_bus {bus}, m_sensor {config.sensor},
	      m_intervalMs {config.defaultIntervalMs} {}

	SensorModule::~SensorModule() noexcept {
		stopTimer(m_measureTimer);
		stopTimer(m_pauseTimer);
	}

	void SensorModule::start() noexcept {
		handleMsg(messages::SetMeasurementEnabled {true});
	}

	void SensorModule::handleMsg(messages::SetMeasurementEnabled const& msg) noexcept {
		if (msg.enabled != m_enabled) {
			m_enabled = msg.enabled;
			if (m_enabled) {
				m_configured = false;           // initialize again
				startTimer(m_measureTimer, 0U); // and measure right away
			} else {
				stopTimer(m_measureTimer);
				if (m_sequence == Sequence::Pausing) {
					stopTimer(m_pauseTimer); // the bus is not held: the sequence ends right here
					m_sequence = Sequence::Idle;
				}
				// Otherwise a running sequence ends at its next signal.
			}
		}
		reportSettings();
	}

	void SensorModule::handleMsg(messages::SetMeasurementInterval const& msg) noexcept {
		std::uint16_t intervalMs {msg.intervalMs};
		if (intervalMs < kMinIntervalMs) {
			intervalMs = kMinIntervalMs;
		} else if (intervalMs > kMaxIntervalMs) {
			intervalMs = kMaxIntervalMs;
		} else {
			// in range
		}
		m_intervalMs = intervalMs;
		if (m_enabled) {
			startTimer(m_measureTimer, m_intervalMs); // continue with the new interval
		}
		reportSettings();
	}

	void SensorModule::handleTimeout(gnd::timer::TimerId const timerId) noexcept {
		switch (timerId) {
			case MeasureTimer::kId:
				startTimer(m_measureTimer, m_intervalMs);
				if (m_sequence == Sequence::Idle) {
					m_initializing = !m_configured;
					m_state = kStateIdle;
					m_sequence = Sequence::WaitingForBus;
					m_bus.request(moduleId());
				}
				// Otherwise the previous sequence is still running (bus occupied): this measurement is skipped.
				break;
			case PauseTimer::kId:
				// Only started in Pausing and stopped when switching off there.
				m_sequence = Sequence::WaitingForBus;
				m_bus.request(moduleId());
				break;
			default:
				app_assert(false, AppAssertId::UnexpectedTimeout);
				break;
		}
	}

	void SensorModule::handleSignal(config::SignalId const signal) noexcept {
		switch (signal) {
			case config::SignalId::I2c1Ready:
				if ((m_sequence == Sequence::WaitingForBus) && m_bus.isOwner(moduleId())) {
					if (m_enabled) {
						run();
					} else {
						endSequence(); // switched off while waiting for the bus
					}
				}
				break;
			case config::SignalId::I2c1Done:
				if ((m_sequence == Sequence::TransferRunning) && !m_bus.isBusy()) {
					onTransferDone();
				}
				break;
			default:
				app_assert(false, AppAssertId::UnexpectedSignal);
				break;
		}
	}

	void SensorModule::beginTransfer() noexcept {
		app_assert(!m_transferStarted, AppAssertId::SensorHookMisuse); // at most one transfer per call
		m_transferStarted = true;
	}

	void SensorModule::run() noexcept {
		bool again {true};
		while (again) {
			gnd::timer::Tick pauseMs {0U};
			m_transferStarted = false;
			messages::SensorFault const fault {m_initializing ? handleInit(m_state, pauseMs)
			                                                  : handleRead(m_state, pauseMs)};
			m_pauseMs = pauseMs;
			if (fault != messages::SensorFault::None) {
				app_assert(!m_transferStarted, AppAssertId::SensorHookMisuse); // report it with the next state
				fail(fault);
				again = false;
			} else if (m_transferStarted) {
				m_sequence = Sequence::TransferRunning; // continues in onTransferDone()
				again = false;
			} else {
				again = advance();
			}
		}
	}

	bool SensorModule::advance() noexcept {
		bool callAgain {false};
		if (m_pauseMs > 0U) {
			app_assert(m_state != kStateIdle, AppAssertId::SensorHookMisuse); // a pause needs a following state
			endSequence();
			m_sequence = Sequence::Pausing;
			startTimer(m_pauseTimer, m_pauseMs);
		} else if (m_state != kStateIdle) {
			callAgain = true;
		} else if (m_initializing) {
			m_configured = true;
			m_initializing = false; // the measurement follows in the same reservation
			callAgain = true;
		} else {
			endSequence(); // measurement complete
		}
		return callAgain;
	}

	void SensorModule::onTransferDone() noexcept {
		I2c1Bus::Result const result {m_bus.result()};
		if (result != I2c1Bus::Result::Ok) {
			fail((result == I2c1Bus::Result::Nack) ? messages::SensorFault::Nack : messages::SensorFault::BusError);
		} else if (!m_enabled) {
			endSequence(); // switched off during the transfer
		} else if (advance()) {
			run();
		} else {
			// paused or complete: advance() has set the sequence
		}
	}

	void SensorModule::fail(messages::SensorFault const fault) noexcept {
		m_configured = false; // initialize again with the next measurement
		m_state = kStateIdle;
		endSequence();
		minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(messages::SensorFailed {m_sensor, fault});
	}

	void SensorModule::endSequence() noexcept {
		m_sequence = Sequence::Idle;
		m_bus.release(moduleId());
	}

	void SensorModule::reportSettings() noexcept {
		minerva::Dispatcher::sendMsg<config::ModuleId::ConsoleModule>(
		    messages::MeasurementChanged {m_sensor, m_enabled, m_intervalMs});
	}
} // namespace app
