#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace rmt {

using SteadyTime = std::chrono::steady_clock::time_point;
using RawTopicHandler = std::function<void(
    std::string_view topic,
    std::span<const std::byte> payload,
    SteadyTime received_at)>;

enum class RouterStatus {
  kRouted,
  kUnknownTopic,
  kNestedType,
  kNoHandler,
  kDuplicateHandler,
};

struct RouterResult {
  RouterStatus status{RouterStatus::kNoHandler};
};

class TopicRouter {
 public:
  [[nodiscard]] RouterResult registerHandler(
      std::string_view topic,
      RawTopicHandler handler,
      bool replace = false);

  [[nodiscard]] RouterResult route(
      std::string_view topic,
      std::span<const std::byte> payload,
      SteadyTime received_at) const;

  [[nodiscard]] std::vector<std::string> subscribedTopics() const;
  [[nodiscard]] std::size_t handlerCount() const { return handlers_.size(); }

 private:
  std::unordered_map<std::string, RawTopicHandler> handlers_;
};

[[nodiscard]] const char* toString(RouterStatus status);

}  // namespace rmt
