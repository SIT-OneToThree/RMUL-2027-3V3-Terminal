#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

namespace rmt {

using SteadyTime = std::chrono::steady_clock::time_point;

enum class LinkState {
  kDisabled,
  kNoData,
  kLive,
  kStale,
};

struct LinkHealth {
  LinkState mqtt{LinkState::kDisabled};
  LinkState video{LinkState::kDisabled};
  std::optional<std::int64_t> mqtt_age_ms;
  std::optional<std::int64_t> video_age_ms;
};

class HealthMonitor {
 public:
  HealthMonitor(
      std::chrono::milliseconds mqtt_stale_after,
      std::chrono::milliseconds video_stale_after);

  void setMqttEnabled(bool enabled);
  void setVideoEnabled(bool enabled);
  void markMqttData(SteadyTime now);
  void markVideoFrame(SteadyTime now);

  [[nodiscard]] LinkHealth evaluate(SteadyTime now) const;

 private:
  std::chrono::milliseconds mqtt_stale_after_;
  std::chrono::milliseconds video_stale_after_;
  bool mqtt_enabled_{true};
  bool video_enabled_{true};
  std::optional<SteadyTime> last_mqtt_;
  std::optional<SteadyTime> last_video_;
};

[[nodiscard]] const char* toString(LinkState state);

}  // namespace rmt
