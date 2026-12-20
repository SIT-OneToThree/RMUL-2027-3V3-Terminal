#pragma once

#include <cstddef>
#include <chrono>
#include <span>

namespace rmt {

using SteadyTime = std::chrono::steady_clock::time_point;

// Implement this interface with the official 2027 MQTT/Protobuf adapter.
// The core deliberately does not own MQTT sockets or generated protobuf types.
class IGameDataSource {
 public:
  virtual ~IGameDataSource() = default;
  virtual void poll(SteadyTime now) = 0;
};

// Commands must pass rate, arming and freshness checks before reaching this sink.
class ICommandSink {
 public:
  virtual ~ICommandSink() = default;
  virtual bool publish(std::span<const std::byte> payload, SteadyTime now) = 0;
};

// Implement this with the official video packet parser plus FFmpeg HEVC decoder.
// The core intentionally has no vendor video-header assumptions.
class IVideoReceiver {
 public:
  virtual ~IVideoReceiver() = default;
  virtual void start() = 0;
  virtual void stop() = 0;
  virtual bool isRunning() const = 0;
};

}  // namespace rmt
