#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_flex_containers.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_content.hpp"

namespace grid_wpt {

// Quirks Mode's percentage-height rule does not propagate a grandparent's
// height across Grid. The definite block sets the viewport and clips paint;
// only the inline extent is available to the auto-height Grid.
inline std::string clipped_block(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const Size size{b.get("width"), b.get("height")};
  if (!b.get("hidden") || !(size.width > 0 && size.height > 0) || r.boxes.size() != 3)
    throw std::runtime_error("expected a clipped block with a single Grid");
  StyledElement frame(style_for(b));
  frame.place_layout({{}, size});
  Images images;
  std::size_t i = 1;
  auto child = build_item(r, i, images);
  if (i != r.boxes.size() || !dynamic_cast<const GridElement*>(child.get()) ||
      child->position() != Position::relative || child->grid_placement().external_containing_block)
    throw std::runtime_error("invalid clipped Grid child");
  LayoutInput input;
  input.constraints.min_size.width = input.constraints.max_size.width = size.width;
  const auto extent = child->layout(input).size;
  child->place_layout({grid_relative_offset(*child, size), extent});
  frame.children().push_back(std::move(child));
  PaintList list;
  frame.paint(list);
  return paint_commands(list, images);
}

inline std::string external_host(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest") throw std::runtime_error("expected a paint request");
  if (r.property == "external-flex-column") return column_grid_item(r);
  if (r.property == "external-flex-orthogonal") return orthogonal_grid_item(r);
  if (r.property == "external-clip") return clipped_block(r);
  PaintList list;
  Images images;
  const auto& outer = r.boxes.front();
  if (r.property == "external-break") {
    // The reference has a literal <br>, not a Grid. Each unbreakable
    // word gets an independent line, shaped with the same default font.
    if (r.boxes.size() != 3 || !r.css.empty()) throw std::runtime_error("expected two lines");
    StyledElement flow(Style{});
    for (std::size_t i = 1; i < 3; ++i)
      flow.children().push_back(measured_label(r, r.boxes[i]));
    LayoutInput input;
    input.constraints.max_size.width = outer.get("width");
    (void)flow.layout(input);
    flow.paint(list);
  } else {
    if (r.property != "external-split" || r.boxes.size() != 4 || !r.boxes[2].get("absolute"))
      throw std::runtime_error("expected an out-of-flow text separator");
    std::size_t sep = 2;
    std::vector<GridContent> source;
    source.emplace_back(r.boxes[1].css);
    source.emplace_back(build_item(r, sep, images));
    source.emplace_back(r.boxes[3].css);
    std::size_t index = 1;
    auto items = checked(make_grid_items(std::move(source), [&](std::string word) {
      const auto& label = r.boxes.at(index);
      if (PaintLabel(label).text != word) throw std::runtime_error("unexpected anonymous Grid text");
      index += 2;
      return measured_label(r, label);
    }));
    if (index != 5 || sep != 3) throw std::runtime_error("missing anonymous Grid run");
    GridElement grid(checked(parse_grid_template(r.css, r.context)),
                     {.base=style_for(outer)}, std::move(items));
    (void)grid.layout({});
    grid.paint(list);
  }
  return paint_commands(list, images);
}

} // namespace grid_wpt
