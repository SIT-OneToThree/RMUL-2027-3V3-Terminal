#include "rmt/topic_catalog.hpp"

#include <array>

namespace rmt {
namespace {

constexpr std::array kTopics{
    TopicSpec{"KeyboardMouseControl", TopicDirection::kTerminalToRobot, 75, 0},
    TopicSpec{"CustomControl", TopicDirection::kTerminalToRobot, 75, 60},
    TopicSpec{"GameStatus", TopicDirection::kServerToTerminal, 5, 0},
    TopicSpec{"GlobalUnitStatus", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"GlobalLogisticsStatus", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"GlobalSpecialMechanism", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"Event", TopicDirection::kServerToTerminal, 0, 0},
    TopicSpec{"RobotInjuryStat", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"RobotRespawnStatus", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"RobotStaticStatus", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"RobotDynamicStatus", TopicDirection::kServerToTerminal, 10, 0},
    TopicSpec{"RobotModuleStatus", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"RobotPosition", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"Buff", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"PenaltyInfo", TopicDirection::kServerToTerminal, 0, 0},
    TopicSpec{"RobotPathPlanInfo", TopicDirection::kServerToTerminal, 0, 0},
    TopicSpec{"MapClickInfo", TopicDirection::kServerToTerminal, 0, 0},
    TopicSpec{"MapClickCmd", TopicDirection::kTerminalToServer, 0, 0},
    TopicSpec{"RadarInfoToClient", TopicDirection::kServerToTerminal, 0, 0},
    TopicSpec{"RadarSingleRobotInfo", TopicDirection::kNested, 0, 0},
    TopicSpec{"CustomByteBlock", TopicDirection::kRobotToTerminal, 50, 300},
    TopicSpec{"AssemblyCommand", TopicDirection::kTerminalToServer, 10, 0},
    TopicSpec{"TechCoreMotionStateSync", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"RobotPerformanceSelectionCommand", TopicDirection::kTerminalToServer, 10, 0},
    TopicSpec{"RobotPerformanceSelectionSync", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"CommonCommand", TopicDirection::kTerminalToServer, 10, 0},
    TopicSpec{"RuneActivateCommand", TopicDirection::kTerminalToServer, 10, 0},
    TopicSpec{"RuneStatusSync", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"SentryStatusSync", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"DartCommand", TopicDirection::kTerminalToServer, 10, 0},
    TopicSpec{"DartSelectTargetStatusSync", TopicDirection::kServerToTerminal, 1, 0},
    TopicSpec{"SentryCtrlCommand", TopicDirection::kTerminalToServer, 10, 0},
    TopicSpec{"SentryCtrlResult", TopicDirection::kServerToTerminal, 0, 0},
};

bool canPublishFromTerminal(TopicDirection direction) {
  return direction == TopicDirection::kTerminalToRobot ||
         direction == TopicDirection::kTerminalToServer;
}

}  // namespace

std::span<const TopicSpec> topicCatalog() {
  return std::span<const TopicSpec>(kTopics);
}

const TopicSpec* findTopic(std::string_view name) {
  for (const auto& topic : kTopics) {
    if (topic.name == name) {
      return &topic;
    }
  }
  return nullptr;
}

const char* toString(TopicDirection direction) {
  switch (direction) {
    case TopicDirection::kTerminalToRobot:
      return "terminal_to_robot";
    case TopicDirection::kRobotToTerminal:
      return "robot_to_terminal";
    case TopicDirection::kServerToTerminal:
      return "server_to_terminal";
    case TopicDirection::kTerminalToServer:
      return "terminal_to_server";
    case TopicDirection::kNested:
      return "nested";
  }
  return "unknown";
}

PublishDecision TopicPublishGate::evaluate(
    std::string_view topic,
    std::size_t application_bytes,
    SteadyTime now) {
  const auto* spec = findTopic(topic);
  if (spec == nullptr) {
    return {.allowed = false, .reason = PublishRejectReason::kUnknownTopic};
  }
  if (spec->direction == TopicDirection::kNested) {
    return {.allowed = false, .reason = PublishRejectReason::kNestedType};
  }
  if (!canPublishFromTerminal(spec->direction)) {
    return {.allowed = false, .reason = PublishRejectReason::kWrongDirection};
  }
  if (spec->max_application_bytes != 0U &&
      application_bytes > spec->max_application_bytes) {
    return {.allowed = false, .reason = PublishRejectReason::kPayloadTooLarge};
  }

  const std::string key(topic);
  const auto found = last_publish_.find(key);
  if (spec->max_hz != 0U && found != last_publish_.end()) {
    const auto min_interval_ms =
        (std::uint32_t{1000} + spec->max_hz - 1U) / spec->max_hz;
    const auto min_interval = std::chrono::milliseconds(min_interval_ms);
    if (now - found->second < min_interval) {
      return {.allowed = false, .reason = PublishRejectReason::kRateLimited};
    }
  }

  last_publish_[key] = now;
  return {.allowed = true, .reason = PublishRejectReason::kNone};
}

void TopicPublishGate::reset(std::string_view topic) {
  last_publish_.erase(std::string(topic));
}

void TopicPublishGate::resetAll() { last_publish_.clear(); }

const char* toString(PublishRejectReason reason) {
  switch (reason) {
    case PublishRejectReason::kNone:
      return "none";
    case PublishRejectReason::kUnknownTopic:
      return "unknown_topic";
    case PublishRejectReason::kNestedType:
      return "nested_type";
    case PublishRejectReason::kWrongDirection:
      return "wrong_direction";
    case PublishRejectReason::kPayloadTooLarge:
      return "payload_too_large";
    case PublishRejectReason::kRateLimited:
      return "rate_limited";
  }
  return "unknown";
}

}  // namespace rmt
