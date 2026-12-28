#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"

#include <cmath>

namespace grid_wpt {

// An empty editing host needs space for a caret. It does not acquire
// a synthetic grid item or an implicit track. Use the native normal
// line strut, keeping the original request free of expected sizes.
inline Request editing_host(const Request& source) {
  if (source.kind != "reftest" || source.property != "lane-frame" || source.boxes.size() != 1)
    throw std::runtime_error("expected an empty editing host");
  auto r = source;
  auto& box = r.boxes.front();
  const float editable = box.get("empty_editable");
  box.values.erase("empty_editable");
  if (box.values.contains("height") || box.values.contains("min_height") ||
      (editable != 0 && editable != 1)) throw std::runtime_error("unsupported editing host");
  if (editable) {
    const auto strut = cgpui::measure_text("M", {}, r.context.em).logical_size.height;
    if (!(strut > 0 && std::isfinite(strut))) throw std::runtime_error("invalid editing line height");
    box.values["min_height"] = strut;
  }
  return r;
}

} // namespace grid_wpt
