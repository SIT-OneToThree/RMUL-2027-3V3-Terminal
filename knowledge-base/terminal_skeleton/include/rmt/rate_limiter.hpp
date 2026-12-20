#pragma once

#include <chrono>
#include <optional>

namespace rmt {

using SteadyTime = std::chrono::steady_clock::time_point;

class IntervalRateLimiter {
 public:
  explicit IntervalRateLimiter(std::chrono::milliseconds minimum_interval);

  [[nodiscard]] bool allow(SteadyTime now);
  void reset();

 private:
  std::chrono::milliseconds minimum_interval_;
  std::optional<SteadyTime> last_allowed_;
};

}  // namespace rmt
