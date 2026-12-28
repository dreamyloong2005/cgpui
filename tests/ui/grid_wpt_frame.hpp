#pragma once
#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_paint.hpp"
#include <iomanip>
#include <limits>
namespace grid_wpt {

inline void translate_paint(cgpui::GridElement& root, const Request& r) {
  const auto& b = r.boxes.front();
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& item = r.boxes[i];
    if (!item.values.contains("translate_x") && !item.values.contains("translate_y")) continue;
    if (r.boxes.size() != root.children().size() + 1 || !item.get("stack_level_zero") ||
        item.get("absolute") || !item.values.contains("translate_x") || !item.values.contains("translate_y"))
      throw std::runtime_error("expected a translated Grid leaf");
    root.children()[i - 1]->offset_layout({item.get("translate_x"), item.get("translate_y")});
  }
  const float width = root.layout_bounds().value().size.width, dx = b.get("vertical_parent_width", width) - width;
  root.offset_layout({b.get("shift_x") + dx, b.get("shift_y")});
}

// Report native size even for transparent blocks affecting later positions.
inline std::string framed_paint(const Request& request, const cgpui::GridElement& root,
                                const Images& images) {
  const auto& frame = request.boxes.front();
  auto data = paint(root, images, &frame);
  if (request.property != "lane-frame" && request.property != "grid-panel") return data;
  const auto [origin, size] = root.layout_bounds().value();
  if (origin.x || origin.y || !std::isfinite(size.width) || !std::isfinite(size.height))
    throw std::runtime_error("invalid panel frame");
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << size.width << ' ' << size.height;
  if (request.property == "grid-panel")
    report_inline_line(out, frame, size.height, root.block_baseline(frame.get("last_line") != 0).value_or(size.height));
  return out.str() + " : " + data;
}

} // namespace grid_wpt
