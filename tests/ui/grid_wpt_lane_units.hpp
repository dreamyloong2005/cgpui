#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"

namespace grid_wpt {

// Like the measured label, CSS ch uses the active native font. The
// cascade supplies the multiplier, not a browser's fallback glyph width.
inline Request lane_units(Request r) {
  if (r.boxes.empty() || !r.boxes.front().values.erase("lane_native_ch") || r.kind != "reftest")
    throw std::runtime_error("expected ch-sized lane paints");
  cgpui::FontDescriptor font;
  const bool mono = r.boxes.front().get("ch_mono", 1) != 0;
  if (mono) font.family = "monospace";
  r.context.ch = cgpui::measure_text("0", font, r.context.em).logical_size.width;
  if (!(r.context.ch > 0)) throw std::runtime_error("missing native ch advance");
  for (auto& b : r.boxes) {
    for (const std::string key : {"width", "height", "min_height"}) {
      const auto units = "lane_ch_" + key;
      if (!b.values.contains(units)) continue;
      if (bool(b.get("monospace")) != mono || b.get("text_em") != r.context.em || b.values.contains(key) ||
          !(b.get(units) > 0) || (key == "min_height" && !b.get("vertical")))
        throw std::runtime_error("mixed native ch sizing");
      b.values[key] = r.context.ch * b.get(units);
    }
  }
  return r;
}

} // namespace grid_wpt
