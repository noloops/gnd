// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// PSAL for the console simulation: implementation of the PSAL interface and the link-time hooks of gnd.
//
// I2C1 is simulated at the level of the PSAL (not the registers): startTransfer() stores the transfer,
// Simulation::completeI2c1Transfer() executes it with the simulated sensors (STTS22H, LPS22DF, SHT40, LSM6DSV16X)
// and sends I2c1Done.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "gnd/CriticalSection.h"
#include "gnd/internal/AssertHandler.h"
#include "gnd/timer/Tick.h"
#include "minerva/Dispatcher.h"

#include "psal/I2c1.h"
#include "psal/SerialPort.h"

#include "psal/Simulation.h"

#include "config/SignalId.h"

namespace {
	/// Rises from 0 to amplitude and falls back within periodMs.
	std::uint32_t triangle(gnd::timer::Tick const now, std::uint32_t const periodMs,
	                       std::uint32_t const amplitude) noexcept {
		std::uint32_t const halfPeriodMs {periodMs / 2U};
		std::uint32_t const phase {now % periodMs};
		std::uint32_t const rise {(phase < halfPeriodMs) ? phase : (periodMs - phase)};
		return (rise * amplitude) / halfPeriodMs;
	}

	/// Simulated I2C device. transfer() executes a transfer to the device and returns false if the device does not
	/// acknowledge (NACK).
	class SimulatedDevice {
	public:
		explicit SimulatedDevice(std::uint8_t const address) noexcept : m_address {address} {}
		virtual ~SimulatedDevice() = default;

		[[nodiscard]] bool answers(std::uint8_t const address) const noexcept {
			return m_connected && (address == m_address);
		}

		bool toggleConnected() noexcept {
			m_connected = !m_connected;
			return m_connected;
		}

		[[nodiscard]] virtual bool transfer(std::uint8_t const* pTx, std::size_t txLength, std::uint8_t* pRx,
		                                    std::size_t rxLength, gnd::timer::Tick now) noexcept = 0;

		SimulatedDevice(SimulatedDevice const&)            = delete;
		SimulatedDevice& operator=(SimulatedDevice const&) = delete;
		SimulatedDevice(SimulatedDevice&&)                 = delete;
		SimulatedDevice& operator=(SimulatedDevice&&)      = delete;

	private:
		std::uint8_t const m_address;
		bool m_connected {true};
	};

	/// Simulated register sensor: 256 registers with address auto-increment. The first written byte sets the
	/// register address. Before each read, update() refreshes the output registers.
	class SimulatedRegisterSensor : public SimulatedDevice {
	public:
		using SimulatedDevice::SimulatedDevice;

		[[nodiscard]] bool transfer(std::uint8_t const* const pTx, std::size_t const txLength, std::uint8_t* const pRx,
		                            std::size_t const rxLength, gnd::timer::Tick const now) noexcept override {
			if (txLength > 0U) {
				m_pointer = pTx[0U];
				for (std::size_t i {1U}; i < txLength; ++i) {
					m_registers[m_pointer] = pTx[i];
					++m_pointer;
				}
			}
			if (rxLength > 0U) {
				update(now);
				for (std::size_t i {0U}; i < rxLength; ++i) {
					pRx[i] = m_registers[m_pointer];
					++m_pointer;
				}
			}
			return true;
		}

	protected:
		virtual void update(gnd::timer::Tick now) noexcept = 0;

		std::array<std::uint8_t, 256U> m_registers {}; // indexed by std::uint8_t: never out of range

	private:
		std::uint8_t m_pointer {0U}; // wraps around at 256 like the index range
	};

	/// STTS22H: temperature 22.00 .. 24.00 degree Celsius, one cycle per 20 s, once free-running (CTRL.FREERUN).
	class SimulatedStts22h final : public SimulatedRegisterSensor {
	public:
		SimulatedStts22h() noexcept : SimulatedRegisterSensor {0x38U} {
			m_registers[0x01U] = 0xA0U; // WHOAMI
		}

	private:
		void update(gnd::timer::Tick const now) noexcept override {
			constexpr std::uint8_t kFreerun {0b0000'0100U};
			std::uint32_t const centiCelsius {((m_registers[0x04U] & kFreerun) != 0U) ? (2200U + triangle(now, 20000U, 200U))
			                                                                        : 0U};
			m_registers[0x06U] = static_cast<std::uint8_t>(centiCelsius & 0xFFU); // TEMP_L_OUT
			m_registers[0x07U] = static_cast<std::uint8_t>(centiCelsius >> 8U);   // TEMP_H_OUT
		}
	};

	/// LPS22DF: pressure 967.00 .. 972.00 hPa (one cycle per 30 s) and temperature 23.00 .. 23.50 degree Celsius,
	/// once an ODR is set (CTRL_REG1).
	class SimulatedLps22df final : public SimulatedRegisterSensor {
	public:
		SimulatedLps22df() noexcept : SimulatedRegisterSensor {0x5DU} {
			m_registers[0x0FU] = 0xB4U; // WHO_AM_I
			m_registers[0x12U] = 0x01U; // CTRL_REG3 reset value: IF_ADD_INC
		}

	private:
		void update(gnd::timer::Tick const now) noexcept override {
			constexpr std::uint8_t kOdr {0b0111'1000U};
			bool const running {(m_registers[0x10U] & kOdr) != 0U};
			std::uint32_t const centiHpa {running ? (96700U + triangle(now, 30000U, 500U)) : 0U};
			std::uint32_t const pressure {(centiHpa * 4096U) / 100U}; // LSB = 1/4096 hPa
			std::uint32_t const centiCelsius {running ? (2300U + triangle(now, 30000U, 50U)) : 0U};
			m_registers[0x28U] = static_cast<std::uint8_t>(pressure & 0xFFU);         // PRESS_OUT_XL
			m_registers[0x29U] = static_cast<std::uint8_t>((pressure >> 8U) & 0xFFU); // PRESS_OUT_L
			m_registers[0x2AU] = static_cast<std::uint8_t>(pressure >> 16U);          // PRESS_OUT_H
			m_registers[0x2BU] = static_cast<std::uint8_t>(centiCelsius & 0xFFU);     // TEMP_OUT_L
			m_registers[0x2CU] = static_cast<std::uint8_t>(centiCelsius >> 8U);       // TEMP_OUT_H
		}
	};

	/// LSM6DSV16X: the board slowly tilts back and forth about the Y axis (one cycle per 8 s), once the data rates are
	/// set (CTRL1, CTRL2). Gravity moves between Z and X; the gyro shows the matching angular rate about Y.
	class SimulatedLsm6dsv16x final : public SimulatedRegisterSensor {
	public:
		SimulatedLsm6dsv16x() noexcept : SimulatedRegisterSensor {0x6BU} {
			m_registers[0x0FU] = 0x70U; // WHO_AM_I
			m_registers[0x12U] = 0x04U; // CTRL3 reset value: IF_INC
		}

	private:
		void update(gnd::timer::Tick const now) noexcept override {
			constexpr std::uint8_t kOdr {0b0000'1111U};
			constexpr std::int32_t kMicroGPerLsb {122};
			constexpr std::int32_t kMdpsPerLsb {35};
			constexpr std::uint32_t kPeriodMs {8000U};
			bool const running {((m_registers[0x10U] & kOdr) != 0U) && ((m_registers[0x11U] & kOdr) != 0U)};
			if (running) {
				// Tilt 0 .. 1000 (as mg on X); Z keeps roughly the rest of 1 g (linear, good enough for a simulation).
				std::int32_t const tilt {static_cast<std::int32_t>(triangle(now, kPeriodMs, 1000U))};
				bool const rising {(now % kPeriodMs) < (kPeriodMs / 2U)};
				std::int32_t const rateMdps {rising ? 45000 : -45000}; // 90 degree in 2 s
				putValue(0x22U, 0);                                  // gyro X
				putValue(0x24U, rateMdps / kMdpsPerLsb);             // gyro Y
				putValue(0x26U, 0);                                  // gyro Z
				putValue(0x28U, (tilt * 1000) / kMicroGPerLsb);          // acceleration X
				putValue(0x2AU, (15 * 1000) / kMicroGPerLsb);            // acceleration Y: small offset
				putValue(0x2CU, ((1000 - tilt) * 1000) / kMicroGPerLsb); // acceleration Z
			}
		}

		/// 16-bit two's complement value, low byte first.
		void putValue(std::uint8_t const address, std::int32_t const value) noexcept {
			std::uint32_t const bits {static_cast<std::uint32_t>(value) & 0xFFFFU};
			m_registers[address] = static_cast<std::uint8_t>(bits & 0xFFU);
			m_registers[static_cast<std::uint8_t>(address + 1U)] = static_cast<std::uint8_t>(bits >> 8U);
		}
	};

	/// SHT40: commands instead of registers. The answer (6 bytes with CRC) is ready kAnswerTime after the command;
	/// a read before that, or without a command, is not acknowledged, like on the real sensor. Temperature
	/// 23.30 .. 23.80 degree Celsius and humidity 40 .. 50 %, one cycle per 40 s.
	class SimulatedSht40 final : public SimulatedDevice {
	public:
		SimulatedSht40() noexcept : SimulatedDevice {0x44U} {}

		[[nodiscard]] bool transfer(std::uint8_t const* const pTx, std::size_t const txLength, std::uint8_t* const pRx,
		                            std::size_t const rxLength, gnd::timer::Tick const now) noexcept override {
			bool acknowledged {true};
			if (txLength > 0U) {
				m_command = pTx[0U];
				m_commandTick = now;
			}
			if (rxLength > 0U) {
				bool const ready {(m_command != kNoCommand) && ((now - m_commandTick) >= kAnswerTime)};
				if (ready && (rxLength == 6U)) {
					answer(pRx, now);
					m_command = kNoCommand;
				} else {
					acknowledged = false;
				}
			}
			return acknowledged;
		}

	private:
		static constexpr std::uint8_t kNoCommand {0x00U};
		static constexpr std::uint8_t kMeasureHighRepeatability {0xFDU};
		static constexpr gnd::timer::Tick kAnswerTime {9U};

		static std::uint8_t crc8(std::uint8_t const msb, std::uint8_t const lsb) noexcept {
			std::array<std::uint8_t, 2U> const data {msb, lsb};
			std::uint8_t crc {0xFFU};
			for (std::uint8_t const byte : data) {
				crc ^= byte;
				for (std::uint32_t bit {0U}; bit < 8U; ++bit) {
					std::uint32_t const shifted {static_cast<std::uint32_t>(crc) << 1U}; // unsigned, not int
					crc = static_cast<std::uint8_t>(((crc & 0x80U) != 0U) ? (shifted ^ 0x31U) : shifted);
				}
			}
			return crc;
		}

		static void putValue(std::uint8_t* const pData, std::uint32_t const value) noexcept {
			pData[0U] = static_cast<std::uint8_t>(value >> 8U);
			pData[1U] = static_cast<std::uint8_t>(value & 0xFFU);
			pData[2U] = crc8(pData[0U], pData[1U]);
		}

		void answer(std::uint8_t* const pData, gnd::timer::Tick const now) const noexcept {
			if (m_command == kMeasureHighRepeatability) {
				std::uint32_t const centiCelsius {2330U + triangle(now, 40000U, 50U)};
				std::uint32_t const centiPercent {4000U + triangle(now, 40000U, 1000U)};
				putValue(&pData[0U], ((centiCelsius + 4500U) * 65535U) / 17500U); // T = -45 + 175 * raw / 65535
				putValue(&pData[3U], ((centiPercent + 600U) * 65535U) / 12500U);  // RH = -6 + 125 * raw / 65535
			} else {
				putValue(&pData[0U], 0x1234U); // serial number (or the answer to any other command)
				putValue(&pData[3U], 0x5678U);
			}
		}

		std::uint8_t m_command {kNoCommand};
		gnd::timer::Tick m_commandTick {0U};
	};

	struct I2cTransfer final {
		config::ModuleId receiver;
		std::uint8_t address;
		std::uint8_t const* pTx;
		std::size_t txLength;
		std::uint8_t* pRx;
		std::size_t rxLength;
	};

	struct SimulationState final {
		gnd::timer::Tick tick;
		bool highPrioRequested;
		bool i2cBusy;
		psal::I2c1::Result i2cResult;
		I2cTransfer i2cTransfer;
	};

	SimulationState g_state {0U, false, false, psal::I2c1::Result::Ok, I2cTransfer {}};
	SimulatedStts22h g_stts22h {};
	SimulatedLps22df g_lps22df {};
	SimulatedSht40 g_sht40 {};
	SimulatedLsm6dsv16x g_lsm6dsv16x {};
} // namespace

namespace psal::sim {
	void Simulation::advanceTick(gnd::timer::Tick const ticks) noexcept {
		g_state.tick += ticks;
	}

	void Simulation::requestHighPrio() noexcept {
		g_state.highPrioRequested = true;
	}

	bool Simulation::takeHighPrioRequest() noexcept {
		bool const requested {g_state.highPrioRequested};
		g_state.highPrioRequested = false;
		return requested;
	}

	void Simulation::completeI2c1Transfer() noexcept {
		if (g_state.i2cBusy) {
			I2cTransfer const& transfer {g_state.i2cTransfer};
			SimulatedDevice* pDevice {nullptr};
			if (g_stts22h.answers(transfer.address)) {
				pDevice = &g_stts22h;
			} else if (g_lps22df.answers(transfer.address)) {
				pDevice = &g_lps22df;
			} else if (g_sht40.answers(transfer.address)) {
				pDevice = &g_sht40;
			} else if (g_lsm6dsv16x.answers(transfer.address)) {
				pDevice = &g_lsm6dsv16x;
			} else {
				// no device at the address, or disconnected
			}
			bool const acknowledged {(pDevice != nullptr) &&
			                         pDevice->transfer(transfer.pTx, transfer.txLength, transfer.pRx, transfer.rxLength,
			                                           g_state.tick)};
			g_state.i2cResult = acknowledged ? I2c1::Result::Ok : I2c1::Result::Nack;
			g_state.i2cBusy = false;
			minerva::Dispatcher::sendSignal(transfer.receiver, config::SignalId::I2c1Done);
		}
	}

	bool Simulation::toggleStts22hConnected() noexcept {
		return g_stts22h.toggleConnected();
	}

	bool Simulation::toggleLps22dfConnected() noexcept {
		return g_lps22df.toggleConnected();
	}

	bool Simulation::toggleSht40Connected() noexcept {
		return g_sht40.toggleConnected();
	}

	bool Simulation::toggleLsm6dsv16xConnected() noexcept {
		return g_lsm6dsv16x.toggleConnected();
	}
} // namespace psal::sim

namespace psal {
	void SerialPort::write(char const* const pText) noexcept {
		static_cast<void>(std::fputs(pText, stdout));
		static_cast<void>(std::fflush(stdout));
	}

	void I2c1::startTransfer(config::ModuleId const moduleId, std::uint8_t const address,
	                         std::uint8_t const* const pTx, std::size_t const txLength, std::uint8_t* const pRx,
	                         std::size_t const rxLength) noexcept {
		g_state.i2cTransfer = I2cTransfer {moduleId, address, pTx, txLength, pRx, rxLength};
		g_state.i2cBusy = true;
	}

	bool I2c1::isBusy() noexcept {
		return g_state.i2cBusy;
	}

	I2c1::Result I2c1::result() noexcept {
		return g_state.i2cResult;
	}
} // namespace psal

namespace gnd::timer {
	Tick getTick() noexcept {
		return g_state.tick;
	}
} // namespace gnd::timer

namespace gnd {
	// The simulation runs in one thread without interrupts.
	CriticalSection::CriticalSection() noexcept { // NOLINT(modernize-use-equals-default): no interrupts
	}

	CriticalSection::~CriticalSection() { // NOLINT(modernize-use-equals-default): no interrupts
	}
} // namespace gnd

namespace gnd::internal {
	void core_assert_hook(config::ScopeId const scopeId, std::uint32_t const arg) noexcept {
		static_cast<void>(std::fflush(stdout));
		static_cast<void>(std::fprintf(stderr, "\nCORE_ASSERT scope=%lu arg=%lu;\n",
		                               static_cast<unsigned long>(scopeId), static_cast<unsigned long>(arg)));
		std::abort();
	}
} // namespace gnd::internal
