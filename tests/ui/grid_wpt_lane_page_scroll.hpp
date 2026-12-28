#pragma once

#include "cgpui/ui/grid_lane_geometry.hpp"
#include "grid_wpt_frame.hpp"

namespace grid_wpt {

// A single fixed block in an otherwise unstyled standards-mode body.
// CSSOM View clamps scrollTo(0, body.scrollHeight) to the document end.
inline std::string lane_page_scroll(const Request& r, cgpui::GridElement& root,
                                    const cgpui::GridLaneLayout& result, const Images& images) {
  using namespace cgpui;
  const auto& box = r.boxes.front();
  const auto margin = box.get("body_margin");
  const auto viewport = r.context.viewport_height;
  if (r.kind != "reftest" || root.children().empty() || margin < 0 || viewport <= 0 ||
      box.get("shift_x") || box.get("shift_y") || result.columns)
    throw std::runtime_error("unexpected lane scroll host");
  std::vector<Rect> bounds;
  for (const auto& child : root.children()) bounds.push_back(child->layout_bounds().value());
  const auto scroll = grid_lane_scroll_size(root.grid_template(), result, {}, bounds);
  const auto size = root.layout_bounds().value().size;
  const auto extent = margin + std::max(scroll.height, size.height + margin);
  if (extent <= viewport || std::floor(extent) != extent ||
      margin + std::max(scroll.width, size.width + margin) > r.context.viewport_width)
    throw std::runtime_error("expected only vertical page scrolling");
  const auto offset = extent - viewport;
  root.offset_layout({margin, margin - offset});
  return std::to_string(static_cast<int>(offset)) + " | " + framed_paint(r, root, images);
}

} // namespace grid_wpt
