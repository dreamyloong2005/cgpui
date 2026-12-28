#pragma once

namespace cgpui {

// Ordinary bitmap uploads, not glyphs, external images or offscreen passes.
inline constexpr unsigned image_cache_idle_frames = 120;

// Frame indices sampled before recording a paint. Other windows may advance
// the same clock. Prefer an early replay to drawing a possibly evicted slot.
[[nodiscard]] constexpr bool image_cache_replay_due(int last_paint, int next_paint) {
  return next_paint < last_paint ||
         static_cast<unsigned>(next_paint) - static_cast<unsigned>(last_paint) > image_cache_idle_frames;
}

} // namespace cgpui
