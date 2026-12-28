#pragma once

#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// Collapsed table: one definite first column and one fixed row. The remaining
// automatic column and row get all free space. Check that every label fits
// without increasing their minima before using this two-by-two shortcut.
inline float display_table(const Request& r, cgpui::LayoutInput input, cgpui::PaintList& paint) {
  using namespace cgpui;
  const auto& layer = r.boxes[1];
  if (layer.get("absolute")) {
    if (layer.values.at("top") || layer.values.at("left"))
      throw std::runtime_error("unexpected table inset");
    StyledElement wrapper(style_for(layer));
    input.constraints.max_size = wrapper.layout(input).size;
  } else if (!r.css.empty() || !r.boxes.front().get("inline_host")) {
    throw std::runtime_error("missing table containing block");
  }
  StyledElement table(style_for(r.boxes[2]));
  const auto [w, h] = table.layout(input).size;
  const auto split = r.boxes[3].values.at("width");
  const auto row = r.boxes[3].values.contains("height") ? 3 : 5;
  const auto fixed = r.boxes[row].values.at("height");
  const auto lower = row == 3 ? h - fixed : fixed;
  if (r.boxes[5].values.at("width") != split || r.boxes[row+1].values.at("height") != fixed ||
      !(split > 0 && split < w && lower > 0 && lower < h))
    throw std::runtime_error("unsupported table allocation");
  for (int i = 0; i < 4; ++i) {
    auto cell = measured_label(r, r.boxes[3+i]);
    const auto measured = cell->layout({}).size;
    const Size size{i % 2 ? w - split : split, i < 2 ? h - lower : lower};
    if (measured.width > size.width || measured.height > size.height)
      throw std::runtime_error("display table overflow");
    (void)cell->layout({.constraints={size, size}});
    cell->offset_layout({i % 2 ? split : 0, i < 2 ? 0 : h - lower});
    cell->paint(paint);
  }
  return w;
}

inline std::string display_diagram(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool in_line = b.get("inline_host");
  if (r.boxes.size() != 7u + in_line + (r.css.empty() ? 0u : 5u))
    throw std::runtime_error("invalid display diagram");
  LayoutInput input;
  auto& room = input.constraints.max_size;
  room.width = in_line ? b.values.at("available_width") : b.values.at("width");
  if (!in_line) room.height = b.values.at("height");
  PaintList list;
  Images images;
  // Paint the full negative-z table first. It must be obscured by the
  // actual Grid cells, not dropped as an assumed redundant background.
  auto width = display_table(r, input, list);
  if (!r.css.empty()) {
    GridElement grid(checked(parse_grid_template(r.css, r.context)), {.base=style_for(r.boxes[7])});
    if ((grid.grid_template().inline_sizing == GridSizing::inline_grid) != in_line)
      throw std::runtime_error("display did not generate the expected outer box");
    const auto strut = measure_text(" ").line_metrics;
    for (std::size_t i = 8; i < 12; ++i) {
      auto cell = r.boxes[i];
      // The first row exports a real text baseline, not Ahem's 0.8em.
      // Its normal line starts with the same strut as the outer line.
      const PaintLabel run(cell);
      cell.values["baseline_y"] = std::max(strut.baseline, run.measure(run.text).line_metrics.baseline);
      auto item = measured_label(r, cell);
      configure(*item, cell, checked(parse_grid_placement(cell.css, r.context)));
      grid.children().push_back(std::move(item));
    }
    width = grid.layout_grid(input).box.size.width;
    if (in_line) align_inline_grid(grid);
    grid.paint(list);
  }
  if (in_line) {
    // Exactly one collapsed space precedes the top-aligned span.
    auto sibling = measured_label(r, r.boxes.back());
    const auto x = width + measure_text(" ").logical_size.width;
    if (x + sibling->layout({}).size.width > room.width)
      throw std::runtime_error("display sibling would wrap");
    sibling->offset_layout({x, 0});
    sibling->paint(list);
  }
  return paint_commands(list, images);
}

} // namespace grid_wpt
