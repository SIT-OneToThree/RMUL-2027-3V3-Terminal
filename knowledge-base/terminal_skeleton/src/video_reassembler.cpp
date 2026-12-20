#include "rmt/video_reassembler.hpp"

#include <algorithm>
#include <limits>

namespace rmt {
namespace {

std::uint16_t readU16Be(std::span<const std::byte> bytes, std::size_t offset) {
  return static_cast<std::uint16_t>(
      (std::to_integer<std::uint8_t>(bytes[offset]) << 8U) |
      std::to_integer<std::uint8_t>(bytes[offset + 1U]));
}

std::uint32_t readU32Be(std::span<const std::byte> bytes, std::size_t offset) {
  return (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset]))
          << 24U) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 1U]))
          << 16U) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 2U]))
          << 8U) |
         static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 3U]));
}

}  // namespace

std::optional<VideoFragmentHeader> parseVideoFragmentHeader(
    std::span<const std::byte> datagram,
    std::size_t header_bytes) {
  if (header_bytes != 8U || datagram.size() <= header_bytes) {
    return std::nullopt;
  }
  return VideoFragmentHeader{
      .frame_id = readU16Be(datagram, 0),
      .fragment_index = readU16Be(datagram, 2),
      .frame_bytes = readU32Be(datagram, 4),
  };
}

VideoReassembler::VideoReassembler(VideoReassemblerConfig config)
    : config_(config) {}

ReassemblyResult VideoReassembler::dropFrame(
    std::uint16_t frame_id,
    ReassemblyStatus status,
    std::uint64_t ReassemblyStats::* counter) {
  pending_.erase(frame_id);
  ++(stats_.*counter);
  return ReassemblyResult{.status = status, .frame = std::nullopt};
}

ReassemblyResult VideoReassembler::ingest(
    std::span<const std::byte> datagram,
    SteadyTime now) {
  ++stats_.datagrams_received;
  expire(now);

  if (datagram.size() > config_.max_datagram_bytes) {
    ++stats_.datagrams_rejected;
    return {.status = ReassemblyStatus::kMalformedFrame, .frame = std::nullopt};
  }

  const auto header = parseVideoFragmentHeader(datagram, config_.header_bytes);
  if (!header.has_value()) {
    ++stats_.datagrams_rejected;
    return {.status = ReassemblyStatus::kMalformedHeader, .frame = std::nullopt};
  }

  if (header->frame_bytes == 0U ||
      header->frame_bytes > config_.max_frame_bytes) {
    ++stats_.datagrams_rejected;
    return {.status = ReassemblyStatus::kMalformedFrame, .frame = std::nullopt};
  }

  const auto payload = datagram.subspan(config_.header_bytes);
  if (payload.empty()) {
    ++stats_.datagrams_rejected;
    return {.status = ReassemblyStatus::kMalformedFrame, .frame = std::nullopt};
  }

  auto it = pending_.find(header->frame_id);
  if (it == pending_.end()) {
    if (pending_.size() >= config_.max_inflight_frames) {
      auto oldest = pending_.begin();
      for (auto candidate = pending_.begin(); candidate != pending_.end(); ++candidate) {
        if (candidate->second.first_seen < oldest->second.first_seen) {
          oldest = candidate;
        }
      }
      pending_.erase(oldest);
      ++stats_.frames_dropped_memory;
    }
    it = pending_
             .emplace(
                 header->frame_id,
                 PendingFrame{
                     .expected_bytes = header->frame_bytes,
                     .fragments = {},
                     .first_seen = now,
                     .last_seen = now,
                 })
             .first;
  }

  auto& frame = it->second;
  if (frame.expected_bytes != header->frame_bytes) {
    ++stats_.conflicting_fragments;
    return dropFrame(
        header->frame_id,
        ReassemblyStatus::kConflictingFragment,
        &ReassemblyStats::frames_dropped_malformed);
  }

  frame.last_seen = now;
  const auto existing = frame.fragments.find(header->fragment_index);
  if (existing != frame.fragments.end()) {
    if (std::equal(
            existing->second.begin(),
            existing->second.end(),
            payload.begin(),
            payload.end())) {
      ++stats_.duplicate_fragments;
      return {.status = ReassemblyStatus::kDuplicateFragment, .frame = std::nullopt};
    }
    ++stats_.conflicting_fragments;
    return dropFrame(
        header->frame_id,
        ReassemblyStatus::kConflictingFragment,
        &ReassemblyStats::frames_dropped_malformed);
  }

  const auto next_received_bytes = frame.received_bytes + payload.size();
  if (next_received_bytes > frame.expected_bytes) {
    ++stats_.datagrams_rejected;
    return dropFrame(
        header->frame_id,
        ReassemblyStatus::kMalformedFrame,
        &ReassemblyStats::frames_dropped_malformed);
  }

  frame.fragments.emplace(
      header->fragment_index,
      std::vector<std::byte>(payload.begin(), payload.end()));
  frame.received_bytes = next_received_bytes;

  if (frame.received_bytes != frame.expected_bytes) {
    return {.status = ReassemblyStatus::kFragmentStored, .frame = std::nullopt};
  }

  std::vector<std::byte> complete;
  complete.reserve(frame.expected_bytes);
  for (const auto& [index, bytes] : frame.fragments) {
    (void)index;
    complete.insert(complete.end(), bytes.begin(), bytes.end());
  }
  if (complete.size() != frame.expected_bytes) {
    ++stats_.datagrams_rejected;
    return dropFrame(
        header->frame_id,
        ReassemblyStatus::kMalformedFrame,
        &ReassemblyStats::frames_dropped_malformed);
  }

  VideoFrame result{
      .frame_id = header->frame_id,
      .bytes = std::move(complete),
      .completed_at = now,
  };
  pending_.erase(it);
  ++stats_.frames_completed;
  stats_.bytes_completed += result.bytes.size();
  return {.status = ReassemblyStatus::kFrameComplete, .frame = std::move(result)};
}

void VideoReassembler::expire(SteadyTime now) {
  for (auto it = pending_.begin(); it != pending_.end();) {
    if (now - it->second.last_seen > config_.fragment_timeout) {
      it = pending_.erase(it);
      ++stats_.frames_dropped_timeout;
    } else {
      ++it;
    }
  }
}

void VideoReassembler::reset() {
  pending_.clear();
  stats_ = {};
}

const char* toString(ReassemblyStatus status) {
  switch (status) {
    case ReassemblyStatus::kFragmentStored:
      return "fragment_stored";
    case ReassemblyStatus::kFrameComplete:
      return "frame_complete";
    case ReassemblyStatus::kMalformedHeader:
      return "malformed_header";
    case ReassemblyStatus::kMalformedFrame:
      return "malformed_frame";
    case ReassemblyStatus::kDuplicateFragment:
      return "duplicate_fragment";
    case ReassemblyStatus::kConflictingFragment:
      return "conflicting_fragment";
  }
  return "unknown";
}

}  // namespace rmt
