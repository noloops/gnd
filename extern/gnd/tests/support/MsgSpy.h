// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

#ifndef TESTS_SUPPORT_MSGSPY_h
#define TESTS_SUPPORT_MSGSPY_h

#include <cstdint>
#include <cstring>
#include <functional>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "gnd/RawMsg.h"
#include "gnd/TypeId.h"

#include "config/ModuleId.h"

namespace testsupport {
	/// Test spy: records sent messages and verifies them in sending order (FIFO).
	/// The application feeds it from its mocked send function:  spy.record(rawMsg);
	///
	///     EXPECT_TRUE(spy.verifyNext<messages::SetBlinkInterval>(config::ModuleId::LedModule,
	///         [](messages::SetBlinkInterval const& msg) { return msg.intervalMs == 500U; }));
	///     EXPECT_TRUE(spy.verifyNoMoreMsgs());
	///
	/// The checks return ::testing::AssertionResult: the caller decides between EXPECT_TRUE and
	/// ASSERT_TRUE, and gtest reports the failing line in the test together with the reason.
	class MsgSpy final {
	public:
		void record(gnd::RawMsg const& rawMsg) {
			std::vector<std::uint8_t> data(rawMsg.size);
			std::memcpy(data.data(), rawMsg.pData, rawMsg.size);
			sentMsgs.push_back(SentMsg {rawMsg.receiver, rawMsg.typeId, data});
		}

		/// Checks receiver, type and the predicate on the oldest message and removes it,
		/// even if the check fails (subsequent checks keep their order).
		///
		/// The failure message names the expected receiver and typeId, followed by the first deviation:
		///     expected receiver 513, typeId 1: actual receiver 514
		template <typename TMsg>
		[[nodiscard]] ::testing::AssertionResult verifyNext(config::ModuleId const receiver,
		                                                    std::function<bool(TMsg const&)> const& predicate) {
			using ModuleIdType = std::underlying_type_t<config::ModuleId>;
			using TypeIdType = std::underlying_type_t<gnd::TypeId>;
			constexpr gnd::TypeId kTypeId {gnd::TypeIdOf<TMsg>::kValue};

			::testing::AssertionResult failure {::testing::AssertionFailure()
			                                    << "expected receiver " << static_cast<ModuleIdType>(receiver)
			                                    << ", typeId " << static_cast<TypeIdType>(kTypeId) << ": "};
			if (sentMsgs.empty()) {
				return failure << "no message left";
			}
			SentMsg const sentMsg {sentMsgs.front()};
			sentMsgs.erase(sentMsgs.begin());

			if (sentMsg.receiver != receiver) {
				return failure << "actual receiver " << static_cast<ModuleIdType>(sentMsg.receiver);
			}
			if (sentMsg.typeId != kTypeId) {
				return failure << "actual typeId " << static_cast<TypeIdType>(sentMsg.typeId);
			}
			if (sentMsg.data.size() != sizeof(TMsg)) {
				return failure << "actual size " << sentMsg.data.size() << " (expected " << sizeof(TMsg) << ")";
			}
			TMsg msg {};
			std::memcpy(&msg, sentMsg.data.data(), sizeof(TMsg));
			if (!predicate(msg)) {
				return failure << "predicate failed";
			}
			return ::testing::AssertionSuccess();
		}

		[[nodiscard]] ::testing::AssertionResult verifyNoMoreMsgs() const {
			if (sentMsgs.empty()) {
				return ::testing::AssertionSuccess();
			}
			return ::testing::AssertionFailure() << sentMsgs.size() << " message(s) left";
		}

	private:
		/// Copy of the data (RawMsg is only a view).
		struct SentMsg final {
			config::ModuleId receiver;
			gnd::TypeId typeId;
			std::vector<std::uint8_t> data;
		};

		std::vector<SentMsg> sentMsgs {};
	};
} // namespace testsupport

#endif // TESTS_SUPPORT_MSGSPY_h
