#include "rmt/health_monitor.hpp"
#include "rmt/json_line.hpp"
#include "rmt/model.hpp"
#include "rmt/rate_limiter.hpp"
#include "rmt/topic_catalog.hpp"
#include "rmt/topic_router.hpp"
#include "rmt/video_reassembler.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

namespace {

using namespace std::chrono_literals;

void testHealthMonitor() {
  rmt::HealthMonitor health(100ms, 200ms);
  const auto t0 = rmt::SteadyTime{};

  auto state = health.evaluate(t0);
  assert(state.mqtt == rmt::LinkState::kNoData);
  assert(state.video == rmt::LinkState::kNoData);

  health.markMqttData(t0);
  health.markVideoFrame(t0);
  state = health.evaluate(t0 + 50ms);
  assert(state.mqtt == rmt::LinkState::kLive);
  assert(state.video == rmt::LinkState::kLive);

  state = health.evaluate(t0 + 101ms);
  assert(state.mqtt == rmt::LinkState::kStale);
  assert(state.video == rmt::LinkState::kLive);

  health.setMqttEnabled(false);
  state = health.evaluate(t0 + 201ms);
  assert(state.mqtt == rmt::LinkState::kDisabled);
  assert(state.video == rmt::LinkState::kStale);
}

void testRateLimiter() {
  rmt::IntervalRateLimiter limiter(100ms);
  const auto t0 = rmt::SteadyTime{};
  assert(limiter.allow(t0));
  assert(!limiter.allow(t0 + 99ms));
  assert(limiter.allow(t0 + 100ms));
  limiter.reset();
  assert(limiter.allow(t0 + 101ms));
}

void testJsonEscaping() {
  assert(rmt::escapeJson("a\"b\\c\n") == "a\\\"b\\\\c\\n");
  rmt::JsonLine line;
  line.add("event", "test").add("message", "a\"b");
  assert(line.serialize() == "{\"event\":\"test\",\"message\":\"a\\\"b\"}");
}

void testGamePhaseMapping() {
  assert(rmt::gamePhaseFromProtocol(0) == rmt::GamePhase::kUnknown);
  assert(rmt::gamePhaseFromProtocol(1) == rmt::GamePhase::kPreparing);
  assert(rmt::gamePhaseFromProtocol(4) == rmt::GamePhase::kRunning);
  assert(rmt::gamePhaseFromProtocol(5) == rmt::GamePhase::kSettlement);
  assert(rmt::gamePhaseFromProtocol(99) == rmt::GamePhase::kUnknown);
}

std::vector<std::byte> makeDatagram(
    std::uint16_t frame_id,
    std::uint16_t fragment_index,
    std::uint32_t frame_bytes,
    const std::vector<std::byte>& payload) {
  std::vector<std::byte> result(8U + payload.size());
  const auto put16 = [&](std::size_t offset, std::uint16_t value) {
    result[offset] = static_cast<std::byte>((value >> 8U) & 0xffU);
    result[offset + 1U] = static_cast<std::byte>(value & 0xffU);
  };
  const auto put32 = [&](std::size_t offset, std::uint32_t value) {
    result[offset] = static_cast<std::byte>((value >> 24U) & 0xffU);
    result[offset + 1U] = static_cast<std::byte>((value >> 16U) & 0xffU);
    result[offset + 2U] = static_cast<std::byte>((value >> 8U) & 0xffU);
    result[offset + 3U] = static_cast<std::byte>(value & 0xffU);
  };
  put16(0, frame_id);
  put16(2, fragment_index);
  put32(4, frame_bytes);
  std::copy(payload.begin(), payload.end(), result.begin() + 8);
  return result;
}

void testVideoReassembly() {
  rmt::VideoReassembler reassembler(
      rmt::VideoReassemblerConfig{
          .max_inflight_frames = 2,
          .fragment_timeout = 100ms,
      });
  const auto t0 = rmt::SteadyTime{};
  const std::vector<std::byte> first{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
  const std::vector<std::byte> second{std::byte{5}, std::byte{6}, std::byte{7}, std::byte{8}};
  const std::vector<std::byte> third{std::byte{9}, std::byte{10}};
  const auto a = makeDatagram(42, 0, 10, first);
  const auto b = makeDatagram(42, 1, 10, second);
  const auto c = makeDatagram(42, 2, 10, third);

  assert(reassembler.ingest(a, t0).status == rmt::ReassemblyStatus::kFragmentStored);
  assert(
      reassembler.ingest(a, t0 + 1ms).status ==
      rmt::ReassemblyStatus::kDuplicateFragment);
  assert(reassembler.ingest(c, t0 + 2ms).status == rmt::ReassemblyStatus::kFragmentStored);
  const auto completed = reassembler.ingest(b, t0 + 3ms);
  assert(completed.status == rmt::ReassemblyStatus::kFrameComplete);
  assert(completed.frame.has_value());
  assert(completed.frame->bytes.size() == 10U);
  assert(completed.frame->bytes[0] == std::byte{1});
  assert(completed.frame->bytes[9] == std::byte{10});
  assert(reassembler.stats().frames_completed == 1U);

  const auto missing = makeDatagram(43, 0, 8, first);
  assert(reassembler.ingest(missing, t0 + 10ms).status == rmt::ReassemblyStatus::kFragmentStored);
  reassembler.expire(t0 + 111ms);
  assert(reassembler.inflightFrameCount() == 0U);
  assert(reassembler.stats().frames_dropped_timeout == 1U);

  const auto conflictA = makeDatagram(44, 0, 8, first);
  const std::vector<std::byte> conflictPayload{std::byte{8}, std::byte{8}, std::byte{8}, std::byte{8}};
  const auto conflictB = makeDatagram(44, 0, 8, conflictPayload);
  assert(reassembler.ingest(conflictA, t0 + 200ms).status == rmt::ReassemblyStatus::kFragmentStored);
  assert(
      reassembler.ingest(conflictB, t0 + 201ms).status ==
      rmt::ReassemblyStatus::kConflictingFragment);
}

void testTopicCatalogAndPublishGate() {
  assert(rmt::topicCatalog().size() == 33U);
  const auto* game = rmt::findTopic("GameStatus");
  assert(game != nullptr);
  assert(game->direction == rmt::TopicDirection::kServerToTerminal);
  assert(game->max_hz == 5U);
  const auto* custom = rmt::findTopic("CustomControl");
  assert(custom != nullptr);
  assert(custom->max_application_bytes == 60U);

  rmt::TopicPublishGate gate;
  const auto t0 = rmt::SteadyTime{};
  auto decision = gate.evaluate("GameStatus", 20, t0);
  assert(!decision.allowed);
  assert(decision.reason == rmt::PublishRejectReason::kWrongDirection);
  decision = gate.evaluate("CustomControl", 61, t0);
  assert(decision.reason == rmt::PublishRejectReason::kPayloadTooLarge);
  decision = gate.evaluate("CustomControl", 60, t0);
  assert(decision.allowed);
  decision = gate.evaluate("CustomControl", 60, t0);
  assert(decision.reason == rmt::PublishRejectReason::kRateLimited);
  decision = gate.evaluate("CustomControl", 60, t0 + 14ms);
  assert(decision.allowed);
  decision = gate.evaluate("AssemblyCommand", 8, t0);
  assert(decision.allowed);
  decision = gate.evaluate("AssemblyCommand", 8, t0 + 99ms);
  assert(decision.reason == rmt::PublishRejectReason::kRateLimited);
  decision = gate.evaluate("AssemblyCommand", 8, t0 + 100ms);
  assert(decision.allowed);
  decision = gate.evaluate("RadarSingleRobotInfo", 8, t0);
  assert(decision.reason == rmt::PublishRejectReason::kNestedType);
  decision = gate.evaluate("NotARealTopic", 8, t0);
  assert(decision.reason == rmt::PublishRejectReason::kUnknownTopic);
}

void testTopicRouter() {
  rmt::TopicRouter router;
  int calls = 0;
  std::size_t last_size = 0;
  const auto handler = [&](std::string_view topic, std::span<const std::byte> payload, rmt::SteadyTime) {
    assert(topic == "GameStatus");
    ++calls;
    last_size = payload.size();
  };
  auto result = router.registerHandler("GameStatus", handler);
  assert(result.status == rmt::RouterStatus::kRouted);
  result = router.registerHandler("GameStatus", handler);
  assert(result.status == rmt::RouterStatus::kDuplicateHandler);
  result = router.registerHandler("RadarSingleRobotInfo", handler);
  assert(result.status == rmt::RouterStatus::kNestedType);
  result = router.registerHandler("NotARealTopic", handler);
  assert(result.status == rmt::RouterStatus::kUnknownTopic);

  const std::vector<std::byte> payload{std::byte{0x08}, std::byte{0x01}};
  result = router.route("GameStatus", payload, rmt::SteadyTime{});
  assert(result.status == rmt::RouterStatus::kRouted);
  assert(calls == 1);
  assert(last_size == 2U);
  result = router.route("RobotDynamicStatus", payload, rmt::SteadyTime{});
  assert(result.status == rmt::RouterStatus::kNoHandler);
  result = router.route("Unknown", payload, rmt::SteadyTime{});
  assert(result.status == rmt::RouterStatus::kUnknownTopic);
  const auto topics = router.subscribedTopics();
  assert(topics.size() == 1U);
  assert(topics.front() == "GameStatus");
}

}  // namespace

int main() {
  testHealthMonitor();
  testRateLimiter();
  testJsonEscaping();
  testGamePhaseMapping();
  testVideoReassembly();
  testTopicCatalogAndPublishGate();
  testTopicRouter();
  std::cout << "all core tests passed\n";
  return 0;
}
