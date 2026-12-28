#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"

#include <iomanip>
#include <limits>

namespace grid_wpt {

// Independent default-face measurements, without constructing a Grid or
// applying line-height, baseline selection, writing mode or alignment.
inline std::string font_line_metrics(const Request& r) {
  if (!r.property.empty() || !r.css.empty() || r.boxes.size() != 1 ||
      !(r.context.em > 0 && r.context.em <= 128) || r.to.empty() || r.to.size() > 48)
    throw std::runtime_error("expected a single default-face line");
  for (unsigned char c : r.to)
    if (c < 32 || c > 126) throw std::runtime_error("invalid font metric run");
  const auto run = cgpui::measure_text(r.to, {}, r.context.em);
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10) << run.logical_size.width
      << ' ' << run.line_metrics.line_height << ' ' << run.line_metrics.baseline;
  return out.str();
}

} // namespace grid_wpt
