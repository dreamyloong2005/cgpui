#pragma once

#include "grid_wpt_bounds.hpp"
#include "grid_wpt_table_crash.hpp"
#include "grid_wpt_table_item.hpp"
#include "grid_wpt_table_paint.hpp"

namespace grid_wpt {

inline std::string table_layout(const Request& r) {
  using namespace cgpui;
  if (r.property == "table-cell-crash") return table_cell_crash(r);
  const auto& frame = r.boxes.front();
  const auto& b = r.boxes.at(1);
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base = style_for(frame)});
  auto child = std::make_unique<TableItem>(r, b);
  configure(*child, b, checked(parse_grid_placement(b.css, r.context)));
  root.children().push_back(std::move(child));
  if (r.kind == "geometry") {
    if (!r.to.empty()) throw std::runtime_error("unexpected static table mutation");
    (void)root.layout({});
    return measured_bounds(root);
  }
  if (r.kind != "reftest") throw std::runtime_error("unsupported table request");
  // Capture each flush for audit, but only paint the final frame. The
  // independently parsed reference has no mutations and flushes just once.
  std::ostringstream frames;
  const auto flush = [&](float width) {
    LayoutInput input;
    input.constraints.max_size.width = width;
    const auto size = root.layout(input).size;
    const auto item = root.child()->layout_bounds().value().size;
    frames << ' ' << size.width << ' ' << size.height << ' ' << item.width << ' ' << item.height;
  };
  const float viewport = r.context.viewport_width;
  if (!(viewport > 0)) throw std::runtime_error("missing table viewport");
  flush(viewport);
  if (frame.values.contains("narrow_vw")) {
    if (!r.to.empty() || !(frame.get("narrow_vw") > 0 && frame.get("narrow_vw") < 100))
      throw std::runtime_error("invalid body width change");
    flush(viewport * frame.get("narrow_vw") / 100);
    flush(viewport);
  } else if (!r.to.empty()) {
    const auto updated = checked(parse_grid_placement(r.to, r.context));
    if (!updated.limits.min_height) throw std::runtime_error("missing min-height write");
    root.child()->set_grid_placement(updated);
    flush(viewport);
  }
  return frames.str() + table_paint(root);
}

} // namespace grid_wpt
