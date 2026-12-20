#include "rmt/health_monitor.hpp"
#include "rmt/json_line.hpp"
#include "rmt/model.hpp"
#include "rmt/rate_limiter.hpp"

#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

using namespace std::chrono_literals;

std::string localTimestamp() {
  const auto now = std::chrono::system_clock::now();
  const auto time = std::chrono::system_clock::to_time_t(now);
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &time);
#else
  localtime_r(&time, &local);
#endif
  std::ostringstream out;
  out << std::put_time(&local, "%Y-%m-%dT%H:%M:%S");
  return out.str();
}

std::string compactTimestamp() {
  const auto now = std::chrono::system_clock::now();
  const auto time = std::chrono::system_clock::to_time_t(now);
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &time);
#else
  localtime_r(&time, &local);
#endif
  std::ostringstream out;
  out << std::put_time(&local, "%Y%m%d_%H%M%S");
  return out.str();
}

std::string optionalAge(const std::optional<std::int64_t>& age) {
  return age.has_value() ? std::to_string(*age) : "n/a";
}

}  // namespace

int main(int argc, char** argv) {
  std::filesystem::path log_dir = "logs/runtime";
  if (argc > 1) {
    log_dir = argv[1];
  }

  try {
    std::filesystem::create_directories(log_dir);
    const auto log_path = log_dir / ("terminal_mock_" + compactTimestamp() + ".jsonl");

    rmt::HealthMonitor health(1200ms, 1200ms);
    rmt::IntervalRateLimiter command_rate(100ms);
    rmt::GameStatus game;
    game.round = 1;
    game.total_rounds = 2;
    game.phase = rmt::GamePhase::kPreparing;
    game.remaining_seconds = 120;

    const auto start = rmt::SteadyTime{};
    int sent_commands = 0;
    int dropped_commands = 0;

    for (int tick = 0; tick < 800; ++tick) {
      const auto now = start + std::chrono::milliseconds(tick * 10);

      health.setMqttEnabled(tick < 80 || tick >= 160);
      health.setVideoEnabled(tick < 400 || tick >= 560);

      if (tick >= 80 && tick < 160) {
        game.phase = rmt::GamePhase::kUnknown;
      } else {
        game.phase = tick < 200 ? rmt::GamePhase::kPreparing
                               : tick < 400 ? rmt::GamePhase::kCountdown
                                            : rmt::GamePhase::kRunning;
        if (tick % 10 == 0) {
          health.markMqttData(now);
        }
      }

      if ((tick < 400 || tick >= 560) && tick % 2 == 0) {
        health.markVideoFrame(now);
      }

      if (command_rate.allow(now)) {
        ++sent_commands;
      } else {
        ++dropped_commands;
      }

      if (tick % 20 == 0) {
        const auto link = health.evaluate(now);
        std::cout << "tick=" << tick << " mqtt=" << rmt::toString(link.mqtt)
                  << " age_ms=" << optionalAge(link.mqtt_age_ms)
                  << " video=" << rmt::toString(link.video)
                  << " age_ms=" << optionalAge(link.video_age_ms)
                  << " commands=" << sent_commands << '/' << dropped_commands << '\n';

        rmt::JsonLine log;
        log.add("ts", localTimestamp())
            .add("event", "health_snapshot")
            .add("tick", std::to_string(tick))
            .add("mqtt", rmt::toString(link.mqtt))
            .add("mqtt_age_ms", optionalAge(link.mqtt_age_ms))
            .add("video", rmt::toString(link.video))
            .add("video_age_ms", optionalAge(link.video_age_ms))
            .add("commands_sent", std::to_string(sent_commands))
            .add("commands_dropped", std::to_string(dropped_commands));
        log.appendTo(log_path);
      }
    }

    std::cout << "mock log: " << log_path.string() << '\n';
    return sent_commands > 0 ? 0 : 1;
  } catch (const std::exception& error) {
    std::cerr << "fatal: " << error.what() << '\n';
    return 2;
  }
}
