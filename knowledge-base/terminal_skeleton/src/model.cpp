#include "rmt/model.hpp"

namespace rmt {

const char* toString(GamePhase phase) {
  switch (phase) {
    case GamePhase::kUnknown:
      return "unknown";
    case GamePhase::kPreparing:
      return "preparing";
    case GamePhase::kSelfCheck:
      return "self_check";
    case GamePhase::kCountdown:
      return "countdown";
    case GamePhase::kRunning:
      return "running";
    case GamePhase::kSettlement:
      return "settlement";
  }
  return "unknown";
}

GamePhase gamePhaseFromProtocol(std::uint8_t game_progress) {
  switch (game_progress) {
    case 1:
      return GamePhase::kPreparing;
    case 2:
      return GamePhase::kSelfCheck;
    case 3:
      return GamePhase::kCountdown;
    case 4:
      return GamePhase::kRunning;
    case 5:
      return GamePhase::kSettlement;
    default:
      return GamePhase::kUnknown;
  }
}

}  // namespace rmt
