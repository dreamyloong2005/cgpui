#pragma once

#include "grid_wpt_paragraph.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

inline cgpui::GridTextScope ink_scope(const Box& b, const std::string& name, bool grid = false) {
  cgpui::GridTextScope scope;
  scope.grid_container = grid;
  if (b.values.contains(name + "_line_r")) scope.first_line_color = box_color(b, name + "_line_");
  if (b.values.contains(name + "_letter_r")) scope.first_letter_color = box_color(b, name + "_letter_");
  return scope;
}

inline std::string first_text_paint(const Request& r, const std::string& source) {
  using namespace cgpui;
  const bool floating = r.property == "first-text-float";
  const auto& b = r.boxes.front();
  const bool body = b.get("body_grid"), nested = b.get("nested");
  if (r.kind != "reftest" || r.boxes.size() < 2 || r.boxes.size() > 129 ||
      (floating && (body || nested || !source.empty())) || (body && nested))
    throw std::runtime_error("unexpected paragraph context");

  std::vector<GridTextScope> path{ink_scope(b, "body", body)};
  if (!floating && !body) path.push_back(ink_scope(b, "grid", true));
  if (nested) path.push_back(ink_scope(b, "item"));
  path.push_back(ink_scope(b, "paragraph"));
  auto paragraph = std::make_unique<ParagraphBox>(r, grid_text_first_colors(box_color(b, "ink_"), path));
  LayoutInput input;
  input.constraints.max_size.width = 800 - 2 * 8; // UA body margins.
  if (floating) {
    // A lone left float shrinks to fit; no preceding floats and no
    // margin collapse at the top of its containing block.
    input.constraints.min_size.width = paragraph->grid_min_content_width(input.scale);
    input.constraints.max_size.width = std::max(input.constraints.max_size.width,
                                                input.constraints.min_size.width);
    (void)paragraph->layout(input);
    paragraph->offset_layout({8, 8});
    PaintList list;
    paragraph->paint(list);
    return paint_commands(list, {});
  }

  GridElement grid(checked(parse_grid_template(source, r.context)));
  if (nested)
    grid.children().push_back(std::make_unique<StyledElement>(Style{}, std::move(paragraph)));
  else
    grid.children().push_back(std::move(paragraph));
  (void)grid.layout_grid(input);
  grid.offset_layout({8, 8});
  return paint(grid);
}

} // namespace grid_wpt
