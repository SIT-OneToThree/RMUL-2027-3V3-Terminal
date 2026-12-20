#include "rmt/health_monitor.hpp"

#include <algorithm>

namespace rmt {
namespace {

std::optional<std::int64_t> ageMs(
    const std::optional<SteadyTime>& last,
    SteadyTime now) {
  if (!last.has_value()) {
    return std::nullopt;
  }
  const auto age = std::chrono::duration_cast<std::chrono::milliseconds>(now - *last);
  return std::max<std::int64_t>(0, age.count());
}

LinkState classify(
    bool enabled,
    const std::optional<std::int64_t>& age,
    std::chrono::milliseconds stale_after) {
  if (!enabled) {
    return LinkState::kDisabled;
  }
  if (!age.has_value()) {
    return LinkState::kNoData;
  }
  return *age <= stale_after.count() ? LinkState::kLive : LinkState::kStale;
}

}  // namespace

HealthMonitor::HealthMonitor(
    std::chrono::milliseconds mqtt_stale_after,
    std::chrono::milliseconds video_stale_after)
    : mqtt_stale_after_(mqtt_stale_after),
      video_stale_after_(video_stale_after) {}

void HealthMonitor::setMqttEnabled(bool enabled) { mqtt_enabled_ = enabled; }

void HealthMonitor::setVideoEnabled(bool enabled) { video_enabled_ = enabled; }

void HealthMonitor::markMqttData(SteadyTime now) { last_mqtt_ = now; }

void HealthMonitor::markVideoFrame(SteadyTime now) { last_video_ = now; }

LinkHealth HealthMonitor::evaluate(SteadyTime now) const {
  const auto mqtt_age = ageMs(last_mqtt_, now);
  const auto video_age = ageMs(last_video_, now);
  return LinkHealth{
      .mqtt = classify(mqtt_enabled_, mqtt_age, mqtt_stale_after_),
      .video = classify(video_enabled_, video_age, video_stale_after_),
      .mqtt_age_ms = mqtt_age,
      .video_age_ms = video_age,
  };
}

const char* toString(LinkState state) {
  switch (state) {
    case LinkState::kDisabled:
      return "disabled";
    case LinkState::kNoData:
      return "no_data";
    case LinkState::kLive:
      return "live";
    case LinkState::kStale:
      return "stale";
  }
  return "unknown";
}

}  // namespace rmt
