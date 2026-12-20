#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace rmt {

using SteadyTime = std::chrono::steady_clock::time_point;

struct VideoFragmentHeader {
  std::uint16_t frame_id{0};
  std::uint16_t fragment_index{0};
  std::uint32_t frame_bytes{0};
};

struct VideoFrame {
  std::uint16_t frame_id{0};
  std::vector<std::byte> bytes;
  SteadyTime completed_at{};
};

enum class ReassemblyStatus {
  kFragmentStored,
  kFrameComplete,
  kMalformedHeader,
  kMalformedFrame,
  kDuplicateFragment,
  kConflictingFragment,
};

struct ReassemblyResult {
  ReassemblyStatus status{ReassemblyStatus::kMalformedFrame};
  std::optional<VideoFrame> frame;
};

struct ReassemblyStats {
  std::uint64_t datagrams_received{0};
  std::uint64_t datagrams_rejected{0};
  std::uint64_t duplicate_fragments{0};
  std::uint64_t conflicting_fragments{0};
  std::uint64_t frames_completed{0};
  std::uint64_t frames_dropped_timeout{0};
  std::uint64_t frames_dropped_memory{0};
  std::uint64_t frames_dropped_malformed{0};
  std::uint64_t bytes_completed{0};
};

struct VideoReassemblerConfig {
  std::size_t header_bytes{8};
  std::size_t max_datagram_bytes{1400};
  std::size_t max_frame_bytes{4U * 1024U * 1024U};
  std::size_t max_inflight_frames{4};
  std::chrono::milliseconds fragment_timeout{100};
};

[[nodiscard]] std::optional<VideoFragmentHeader> parseVideoFragmentHeader(
    std::span<const std::byte> datagram,
    std::size_t header_bytes = 8);

class VideoReassembler {
 public:
  explicit VideoReassembler(VideoReassemblerConfig config = {});

  [[nodiscard]] ReassemblyResult ingest(
      std::span<const std::byte> datagram,
      SteadyTime now);

  void expire(SteadyTime now);
  void reset();

  [[nodiscard]] const ReassemblyStats& stats() const { return stats_; }
  [[nodiscard]] std::size_t inflightFrameCount() const { return pending_.size(); }

 private:
  struct PendingFrame {
    std::uint32_t expected_bytes{0};
    std::size_t received_bytes{0};
    std::map<std::uint16_t, std::vector<std::byte>> fragments;
    SteadyTime first_seen{};
    SteadyTime last_seen{};
  };

  ReassemblyResult dropFrame(
      std::uint16_t frame_id,
      ReassemblyStatus status,
      std::uint64_t ReassemblyStats::* counter);

  VideoReassemblerConfig config_;
  std::unordered_map<std::uint16_t, PendingFrame> pending_;
  ReassemblyStats stats_;
};

[[nodiscard]] const char* toString(ReassemblyStatus status);

}  // namespace rmt
