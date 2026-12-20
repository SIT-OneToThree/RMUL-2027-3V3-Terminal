#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace rmt {

using SteadyTime = std::chrono::steady_clock::time_point;

enum class GamePhase : std::uint8_t {
  kUnknown = 0,
  kPreparing = 1,
  kSelfCheck = 2,
  kCountdown = 3,
  kRunning = 4,
  kSettlement = 5,
};

struct GameStatus {
  std::uint32_t round{0};
  std::uint32_t total_rounds{0};
  std::uint32_t red_score{0};
  std::uint32_t blue_score{0};
  GamePhase phase{GamePhase::kUnknown};
  std::int32_t remaining_seconds{-1};
  bool paused{false};
};

struct OperationalState {
  GameStatus game;
  std::uint64_t source_sequence{0};
  SteadyTime received_at{};
};

[[nodiscard]] const char* toString(GamePhase phase);
[[nodiscard]] GamePhase gamePhaseFromProtocol(std::uint8_t game_progress);

}  // namespace rmt
