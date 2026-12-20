#include "rmt/rate_limiter.hpp"

namespace rmt {

IntervalRateLimiter::IntervalRateLimiter(std::chrono::milliseconds minimum_interval)
    : minimum_interval_(minimum_interval) {}

bool IntervalRateLimiter::allow(SteadyTime now) {
  if (last_allowed_.has_value() && now - *last_allowed_ < minimum_interval_) {
    return false;
  }
  last_allowed_ = now;
  return true;
}

void IntervalRateLimiter::reset() { last_allowed_.reset(); }

}  // namespace rmt
