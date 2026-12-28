#pragma once

#include "grid_wpt_protocol.hpp"

#include <algorithm>

namespace grid_wpt {

// Fixed 1em atoms with a zero-height line strut. The block-axis values
// below are logical; GridIntrinsicMeasurement consumes physical baselines.
inline Box baseline_box(const Box& b, float width, float height, float first, float last) {
  Box out;
  auto& v = out.values;
  v["vertical"] = b.get("vertical");
  v["min_content"] = v["max_content"] = width;
  v["line_height"] = height;
  const std::string key = b.get("vertical") ? "baseline_x" : "baseline_y";
  v[key] = b.get("vertical_rl") ? height - first : first;
  v["last_" + key] = b.get("vertical_rl") ? height - last : last;
  return out;
}

inline Box atomic_metrics(const Box& b) {
  const auto baseline = [&](float em) { return b.get("vertical") ? em / 2 : em; };
  const auto em = b.values.at("inline_atom_em");
  const auto border = b.get("atom_border");
  const auto padding = b.get("atom_padding");
  const auto edge = padding + border;
  if (const float lines = b.get("fieldset_lines")) {
    // The rendered legend is removed from the anonymous content box;
    // its block size can increase the block-start border reservation.
    const float legend = b.values.at("legend_em");
    const float start = padding + std::max(border, legend);
    const float first = start + baseline(em);
    const auto width = std::max(em, legend + 2 * b.values.at("legend_inline_padding"));
    return baseline_box(b, width + 2 * edge, start + lines * em + edge,
                        first, first + (lines - 1) * em);
  }
  const float count = b.get("column_count");
  if (!count) return baseline_box(b, em, em, baseline(em), baseline(em));
  if (!(count > 0 && count <= 12 && static_cast<int>(count) == count))
    throw std::runtime_error("invalid multicol baseline group");

  // One non-fragmented forced-break block per column. The first
  // baseline is the startmost first line and the last is the endmost
  // last line. A spanner before or after the row supersedes that side.
  const float leading = b.get("leading_lines") * em;
  const float trailing = b.get("trailing_lines") * em;
  float width = 0, height = 0, first = 0, last = 0;
  for (int i = 0; i < count; ++i) {
    const auto key = "_" + std::to_string(i);
    const float font = b.values.at("font" + key);
    const float lines = b.values.at("lines" + key);
    if (!(font > 0 && lines >= 1)) throw std::runtime_error("invalid column atoms");
    width = std::max(width, font);
    height = std::max(height, font * lines);
    first = i ? std::min(first, baseline(font)) : baseline(font);
    last = std::max(last, (lines - 1) * font + baseline(font));
  }
  const float extent = leading + height + trailing;
  const float inline_size = count * width + (count - 1) * em; // normal column-gap
  return baseline_box(b, inline_size + 2 * edge, extent + 2 * edge,
                      edge + (leading ? baseline(em) : first),
                      edge + (trailing ? extent - em + baseline(em) : leading + last));
}

} // namespace grid_wpt
