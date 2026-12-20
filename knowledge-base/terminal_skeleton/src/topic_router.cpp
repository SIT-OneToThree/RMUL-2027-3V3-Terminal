#include "rmt/topic_router.hpp"

#include "rmt/topic_catalog.hpp"

#include <algorithm>

namespace rmt {

RouterResult TopicRouter::registerHandler(
    std::string_view topic,
    RawTopicHandler handler,
    bool replace) {
  const auto* spec = findTopic(topic);
  if (spec == nullptr) {
    return {.status = RouterStatus::kUnknownTopic};
  }
  if (spec->direction == TopicDirection::kNested) {
    return {.status = RouterStatus::kNestedType};
  }
  if (!handler) {
    return {.status = RouterStatus::kNoHandler};
  }

  const std::string key(topic);
  const bool exists = handlers_.contains(key);
  if (exists && !replace) {
    return {.status = RouterStatus::kDuplicateHandler};
  }
  handlers_.insert_or_assign(key, std::move(handler));
  return {.status = RouterStatus::kRouted};
}

RouterResult TopicRouter::route(
    std::string_view topic,
    std::span<const std::byte> payload,
    SteadyTime received_at) const {
  const auto* spec = findTopic(topic);
  if (spec == nullptr) {
    return {.status = RouterStatus::kUnknownTopic};
  }
  if (spec->direction == TopicDirection::kNested) {
    return {.status = RouterStatus::kNestedType};
  }

  const auto found = handlers_.find(std::string(topic));
  if (found == handlers_.end()) {
    return {.status = RouterStatus::kNoHandler};
  }
  found->second(topic, payload, received_at);
  return {.status = RouterStatus::kRouted};
}

std::vector<std::string> TopicRouter::subscribedTopics() const {
  std::vector<std::string> topics;
  topics.reserve(handlers_.size());
  for (const auto& [topic, handler] : handlers_) {
    (void)handler;
    topics.push_back(topic);
  }
  std::sort(topics.begin(), topics.end());
  return topics;
}

const char* toString(RouterStatus status) {
  switch (status) {
    case RouterStatus::kRouted:
      return "routed";
    case RouterStatus::kUnknownTopic:
      return "unknown_topic";
    case RouterStatus::kNestedType:
      return "nested_type";
    case RouterStatus::kNoHandler:
      return "no_handler";
    case RouterStatus::kDuplicateHandler:
      return "duplicate_handler";
  }
  return "unknown";
}

}  // namespace rmt
