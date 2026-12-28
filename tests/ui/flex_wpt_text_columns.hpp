#pragma once

#include "grid_wpt_atomic_baselines.hpp"
#include "grid_wpt_words.hpp"

#include <cmath>
#include <stdexcept>

namespace flex_wpt {

// One breakable paragraph, equal columns and no spanners. Both native
// hosts measure the same words at their own authored inline size. Flex,
// not the measurement host, distributes the outside space.
inline grid_wpt::Box balanced_label(const grid_wpt::Box& run) {
  const auto width = run.get("text_column_width");
  const auto gap = run.get("text_column_gap");
  const auto count = run.get("text_column_count");
  const auto height = run.get("line_height");
  if (!(count >= 2 && count <= 12 && count == std::floor(count) && gap > 0 && height > 0))
    throw std::runtime_error("invalid column count or metrics");
  const auto track = (width - (count - 1) * gap) / count;
  if (track < run.get("min_content") || track <= 0 || run.get("vertical"))
    throw std::runtime_error("unsupported overflowing multicol word");
  grid_wpt::WordLayout line;
  line.wrap(run, track);
  const auto rows = std::ceil(line.lines / count);
  if (rows < 1 || (count - 1) * rows >= line.lines)
    throw std::runtime_error("empty multicol fragment");
  const auto baseline = height / 2 + run.get("alphabetic_shift", .3f * run.get("space_width"));
  return grid_wpt::baseline_box(run, width, rows * height, baseline, baseline + (rows - 1) * height);
}

} // namespace flex_wpt
