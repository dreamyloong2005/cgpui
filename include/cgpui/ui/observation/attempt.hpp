#pragma once

#include "cgpui/ui/runtime_ids.hpp"

#include <cstddef>
#include <cstdint>

namespace cgpui {

// Last checkpoint of a draw without a published sample, not a renderer error code.
// not_ready is a deferred acquisition. sample_limit follows a successful present.
enum class AttemptStop { before_stage, render, not_ready, present, after_present, sample_limit };

struct MissedAttempt {
  static constexpr std::size_t max_entries = 128;
  WindowRuntimeId window;
  std::uint64_t generation;
  std::uint64_t attempt; // One-based draw number in this generation, NOT a present sequence.
  std::uint64_t revision; // Resource revision at the start of the draw.
  AttemptStop stop;
  std::uint64_t dropped; // Older entries evicted across all windows since the last take.
  std::uint64_t order = 0; // Shared with AsyncInvalidation in this session.
};

} // namespace cgpui
