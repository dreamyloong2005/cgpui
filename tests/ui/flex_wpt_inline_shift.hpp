#pragma once

#include "grid_wpt_glyph_label.hpp"
#include "grid_wpt_atomic_baselines.hpp"

namespace flex_wpt {

// A single shifted inline forms a line together with the parent's zero-width
// strut. CSS 2.1 leaves the precise super/sub shift to the UA. This host uses
// one third and one fifth of the parent em; both documents use the same face.
inline grid_wpt::Box shifted_inline(const grid_wpt::Box& run) {
  const float em = run.get("text_strut_em");
  const auto shift = run.get("text_shift");
  if (!(em > 0 && em <= 128) || (shift != 1 && shift != -1) || run.values.contains("word_1") ||
      !run.get("sans_serif") || run.get("vertical"))
    throw std::runtime_error("invalid shifted inline");
  auto face = grid_wpt::PaintLabel(run);
  face.em = em;
  const auto strut = face.measure("M").line_metrics;
  const float height = run.get("line_height");
  const float baseline = height * .5F + run.get("alphabetic_shift");
  const float raise = shift > 0 ? em / 3 : -em / 5;
  const float above = std::max(strut.baseline, baseline + raise);
  const float below = std::max(strut.line_height - strut.baseline, height - baseline - raise);
  return grid_wpt::baseline_box(run, run.get("max_content"), above + below, above, above);
}

} // namespace flex_wpt
