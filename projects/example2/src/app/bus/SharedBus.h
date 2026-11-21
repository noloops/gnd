// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef APP_BUS_SHAREDBUS_h
#define APP_BUS_SHAREDBUS_h

#include <array>
#include <cstddef>
#include <cstdint>

#include "minerva/Dispatcher.h"
#include "minerva/UniqueEnumQueue.h"

#include "app/AppAsserts.h"

#include "config/ModuleId.h"
#include "config/SignalId.h"

namespace app {

	/// A bus shared by several modules: one module at a time reserves it for a sequence of transfers.
	///
	/// 1. request(): as soon as the module owns the bus, it receives kReadySignal, also if the bus is free right
	///    away (one code path in the module). Waiting modules are served in FIFO order.
	/// 2. writeRead() / write() / read(): one transfer at a time, only by the owner. Each transfer ends with the done signal
	///    of TBus, also after an error; result() then tells how it ended.
	/// 3. release(): the next waiting module receives kReadySignal. Must be called on every path, also after an
	///    error.
	///
	/// A signal means "check the state": on kReadySignal the module checks isOwner(), on the done signal
	/// !isBusy().
	///
	/// TBus is the platform part (e.g. psal::I2c1): static startTransfer(), isBusy(), result(), a Result enum and
	/// kMaxLength. Only the modules in kUsers may request the bus; who gets a reference is decided by the context
	/// composition.
	///
	/// Used only from the context of its users (no lock), like the TimeoutManager.
	template <config::SignalId kReadySignal, typename TBus, config::ModuleId... kUsers>
	class SharedBus final {
	public:
		using Result = typename TBus::Result;

		constexpr SharedBus() noexcept = default;

		/// The owner must not request again (assert); a module that is already waiting keeps its place.
		void request(config::ModuleId const moduleId) noexcept {
			app_assert(moduleId != m_owner, AppAssertId::BusRequestedTwice);
			app_assert(m_waiting.push(moduleId), AppAssertId::UnknownBusUser);
			if (m_owner == config::ModuleId::None) {
				grantNext();
			}
		}

		/// Only the owner may release, and not while its transfer is running (assert).
		void release(config::ModuleId const moduleId) noexcept {
			app_assert(isOwner(moduleId), AppAssertId::BusNotOwned);
			app_assert(!TBus::isBusy(), AppAssertId::TransferRunning);
			m_owner = config::ModuleId::None;
			grantNext();
		}

		[[nodiscard]] bool isOwner(config::ModuleId const moduleId) const noexcept {
			return (moduleId == m_owner) && (moduleId != config::ModuleId::None);
		}

		/// Writes tx and then, after a repeated start, reads rx (e.g. register address, then register contents).
		/// tx and rx must remain valid until the done signal, and rx must not be read before.
		template <std::size_t kTxLength, std::size_t kRxLength>
		void writeRead(config::ModuleId const moduleId, std::uint8_t const address,
		               std::array<std::uint8_t, kTxLength> const& tx, std::array<std::uint8_t, kRxLength>& rx) noexcept {
			static_assert((kTxLength > 0U) && (kTxLength <= TBus::kMaxLength), "invalid tx length");
			static_assert((kRxLength > 0U) && (kRxLength <= TBus::kMaxLength), "invalid rx length");
			transfer(moduleId, address, tx.data(), kTxLength, rx.data(), kRxLength);
		}

		/// Writes tx (e.g. register address followed by the new contents). tx must remain valid until the done
		/// signal.
		template <std::size_t kTxLength>
		void write(config::ModuleId const moduleId, std::uint8_t const address,
		           std::array<std::uint8_t, kTxLength> const& tx) noexcept {
			static_assert((kTxLength > 0U) && (kTxLength <= TBus::kMaxLength), "invalid tx length");
			transfer(moduleId, address, tx.data(), kTxLength, nullptr, 0U);
		}

		/// Reads rx without writing first (e.g. the answer to a command). rx must remain valid until the done signal
		/// and must not be read before.
		template <std::size_t kRxLength>
		void read(config::ModuleId const moduleId, std::uint8_t const address,
		          std::array<std::uint8_t, kRxLength>& rx) noexcept {
			static_assert((kRxLength > 0U) && (kRxLength <= TBus::kMaxLength), "invalid rx length");
			transfer(moduleId, address, nullptr, 0U, rx.data(), kRxLength);
		}

		/// No temporaries: the transfer runs after the call has returned.
		template <std::size_t kTxLength, std::size_t kRxLength>
		void writeRead(config::ModuleId moduleId, std::uint8_t address, std::array<std::uint8_t, kTxLength> const&& tx,
		               std::array<std::uint8_t, kRxLength>& rx) = delete;
		template <std::size_t kTxLength>
		void write(config::ModuleId moduleId, std::uint8_t address,
		           std::array<std::uint8_t, kTxLength> const&& tx) = delete;

		/// true while a transfer is running.
		[[nodiscard]] bool isBusy() const noexcept {
			return TBus::isBusy();
		}

		/// Result of the last transfer; valid while !isBusy().
		[[nodiscard]] Result result() const noexcept {
			return TBus::result();
		}

		// Not copyable or movable.
		SharedBus(SharedBus const&)            = delete;
		SharedBus& operator=(SharedBus const&) = delete;
		SharedBus(SharedBus&&)                 = delete;
		SharedBus& operator=(SharedBus&&)      = delete;

	private:
		void transfer(config::ModuleId const moduleId, std::uint8_t const address, std::uint8_t const* const pTx,
		              std::size_t const txLength, std::uint8_t* const pRx, std::size_t const rxLength) noexcept {
			app_assert(isOwner(moduleId), AppAssertId::BusNotOwned);
			app_assert(!TBus::isBusy(), AppAssertId::TransferRunning);
			TBus::startTransfer(moduleId, address, pTx, txLength, pRx, rxLength);
		}

		void grantNext() noexcept {
			config::ModuleId next {config::ModuleId::None};
			if (m_waiting.pop(next)) {
				m_owner = next;
				minerva::Dispatcher::sendSignal(next, kReadySignal);
			}
		}

		minerva::UniqueEnumQueue<config::ModuleId, kUsers...> m_waiting {};
		config::ModuleId m_owner {config::ModuleId::None};
	};
} // namespace app

#endif // APP_BUS_SHAREDBUS_h
