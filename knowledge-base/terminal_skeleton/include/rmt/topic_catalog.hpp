#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

namespace rmt {

using SteadyTime = std::chrono::steady_clock::time_point;

enum class TopicDirection {
  kTerminalToRobot,
  kRobotToTerminal,
  kServerToTerminal,
  kTerminalToServer,
  kNested,
};

struct TopicSpec {
  std::string_view name;
  TopicDirection direction;
  std::uint32_t max_hz;
  // Business data bytes, not protobuf wire bytes.
  std::size_t max_application_bytes;
};

[[nodiscard]] std::span<const TopicSpec> topicCatalog();
[[nodiscard]] const TopicSpec* findTopic(std::string_view name);
[[nodiscard]] const char* toString(TopicDirection direction);

enum class PublishRejectReason {
  kNone,
  kUnknownTopic,
  kNestedType,
  kWrongDirection,
  kPayloadTooLarge,
  kRateLimited,
};

struct PublishDecision {
  bool allowed{false};
  PublishRejectReason reason{PublishRejectReason::kUnknownTopic};
};

class TopicPublishGate {
 public:
  [[nodiscard]] PublishDecision evaluate(
      std::string_view topic,
      std::size_t application_bytes,
      SteadyTime now);

  void reset(std::string_view topic);
  void resetAll();

 private:
  std::unordered_map<std::string, SteadyTime> last_publish_;
};

[[nodiscard]] const char* toString(PublishRejectReason reason);

}  // namespace rmt
