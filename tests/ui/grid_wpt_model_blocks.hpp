#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_model_button.hpp"
#include "grid_wpt_model_display.hpp"
#include "grid_wpt_model_empty.hpp"
#include "grid_wpt_model_stale.hpp"
#include "grid_wpt_retained_blocks.hpp"
#include "grid_wpt_nested_blocks.hpp"
#include "grid_wpt_captioned_block.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_container_box.hpp"

namespace grid_wpt {

inline std::string orthogonal_block(const Request& r) {
  using namespace cgpui;
  const auto& frame = r.boxes.front();
  if (r.underlying != "vertical-rl" || r.boxes.size() != 2)
    throw std::runtime_error("unexpected orthogonal Grid container");
  const Size size{frame.values.at("width"), frame.values.at("height")};
  const auto edges = checked(parse_grid_placement(frame.css, r.context));
  const auto style = checked(grid_container_edges({}, edges, size, GridWritingMode::vertical_rl));
  GridElement grid(checked(parse_grid_template(r.css, r.context)), {.base=style});
  Images images;
  std::size_t i = 1;
  grid.children().push_back(build_item(r, i, images));
  const auto box = grid.layout_grid({.constraints={.max_size=size}}).box;
  // A vertical-rl parent starts its first block at the right edge.
  grid.offset_layout({size.width - box.size.width, 0});
  return paint(grid, images);
}

inline std::string margin_blocks(const Request& r, cgpui::LayoutInput input) {
  using namespace cgpui;
  if (r.boxes.size() != 4) throw std::runtime_error("expected three paragraph lines");
  std::vector<AnyElement> labels;
  for (std::size_t i = 1; i <= 3; ++i)
    labels.push_back(measured_label(r, r.boxes[i]));
  if (!r.css.empty()) {
    GridElement grid(checked(parse_grid_template(r.css, r.context)));
    for (std::size_t i = 0; i < labels.size(); ++i) {
      auto& run = labels[i];
      if (i != 1) run = std::make_unique<StyledElement>(Style{}, std::move(run));
      grid.children().push_back(std::move(run));
    }
    (void)grid.layout_grid(input);
    return paint(grid);
  }
  // The floating reference establishes a BFC. The first p's margins
  // collapse through its undecorated parent but not through the float.
  // The second float starts after it, the third clears that float.
  PaintList list;
  float y = 0;
  for (auto& child : labels) {
    const auto box = child->layout(input);
    child->offset_layout({0, y});
    child->paint(list);
    y += box.size.height;
  }
  return paint_commands(list, {});
}

inline std::string float_blocks(const Request& r, cgpui::LayoutInput input) {
  using namespace cgpui;
  std::vector<AnyElement> cells;
  std::size_t i = 1;
  for (int n = 0; n < 4; ++n) {
    const auto& b = r.boxes.at(i++);
    auto cell = std::make_unique<StyledElement>(style_for(b));
    if (!r.css.empty()) configure(*cell, b, checked(parse_grid_placement(b.css, r.context)));
    // Every left float clears all previous floats and contains a
    // single word. Their outer block sizes stack inside this item.
    if (b.get("lines") != (n == 0 || (n == 1 && r.css.empty()) ? 4 : 0))
      throw std::runtime_error("unexpected float label count");
    for (int k = 0; k < b.get("lines"); ++k)
      cell->children().push_back(measured_label(r, r.boxes.at(i++)));
    cells.push_back(std::move(cell));
  }
  if (i != r.boxes.size()) throw std::runtime_error("extra float labels");
  if (!r.css.empty()) {
    GridElement grid(checked(parse_grid_template(r.css, r.context)), {.base=style_for(r.boxes.front())},
                     std::move(cells));
    (void)grid.layout_grid(input);
    return paint(grid);
  }
  PaintList list;
  float x = 0, y = 0, bottom = 0;
  for (std::size_t n = 0; n < cells.size(); ++n) {
    auto& cell = *cells[n];
    const auto width = dynamic_cast<const StyledElement&>(cell).style().preferred_size.width;
    if (n == 2) { x = 0; y = bottom; } // clear:left
    if (!(width > 0) || x + width > input.constraints.max_size.width)
      throw std::runtime_error("reference float wraps");
    auto line = input;
    line.constraints.min_size.width = line.constraints.max_size.width = width;
    const auto size = cell.layout(line).size;
    cell.offset_layout({x, y});
    cell.paint(list);
    x += size.width;
    bottom = std::max(bottom, y + size.height);
  }
  return paint_commands(list, {});
}

inline std::string model_blocks(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.empty()) throw std::runtime_error("missing Grid host");
  if (r.property == "model-padding") return orthogonal_block(r);
  if (r.property == "model-button") return button_first_letter(r);
  if (r.property == "model-display") return display_diagram(r);
  if (r.property == "model-empty") return empty_model_frame(r);
  if (r.property == "model-stale") return stale::replay(r);
  if (r.property == "model-retained") return retained_blocks(r);
  if (r.property.starts_with("model-nested-")) return nested_blocks(r);
  if (r.property == "model-caption") return captioned_block(r);
  LayoutInput input;
  input.constraints.max_size.width = r.boxes.front().values.at("available_width");
  if (r.property == "model-margins") return margin_blocks(r, input);
  if (r.property == "model-floats") return float_blocks(r, input);
  throw std::runtime_error("unknown model fixture");
}

} // namespace grid_wpt
