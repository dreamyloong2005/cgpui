#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "grid_wpt_outlines.hpp"

namespace grid_wpt {

inline std::string absolute_program(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 2 || r.boxes.size() > 4)
    throw std::runtime_error("invalid absolute positioning tree");
  const auto& b = r.boxes[0];
  Images images;
  GridElement root(checked(parse_grid_template(source, r.context)), {.base = style_for(b)});
  std::size_t i = 1;
  root.children().push_back(build_item(r, i, images));
  auto& first = *root.children().front();
  if (r.property == "abspos-outline" && i == 3 && r.boxes.size() == 3) {
    const auto& host = dynamic_cast<const StyledElement&>(first);
    (void)root.layout_grid({});
    root.offset_layout({8, 8});
    PaintList list;
    root.paint(list);
    outline(list, root, b);
    outline(list, host, r.boxes[1]);
    outline(list, *host.children().at(0), r.boxes[2]);
    return paint_commands(list, images);
  }
  const auto prior = root.layout_grid({});
  if (!first.layout_bounds()) throw std::runtime_error("missing initial layout");
  if (r.property == "abspos-insert" && i == 2 && r.boxes.size() == 3) {
    auto child = build_item(r, i, images);
    if (child->position() != Position::absolute) throw std::runtime_error("expected absolute insertion");
    root.children().push_back(std::move(child));
    auto final = root.layout_grid({});
    if (prior.columns.sizes != final.columns.sizes || prior.rows.sizes != final.rows.sizes)
      throw std::runtime_error("insertion altered anonymous sibling's tracks");
    return paint(root, images);
  }
  if (i != r.boxes.size()) throw std::runtime_error("unexpected absolute sibling");
  if (r.property == "abspos-contain" && i == 3 && first.position() == Position::absolute) {
    auto p = checked(parse_grid_placement(r.boxes[1].css + ";left:0px;bottom:0px", r.context));
    first.set_grid_placement(std::move(p));
    auto& grid = dynamic_cast<GridElement&>(first);
    grid.set_grid_template(checked(parse_grid_template(r.to, r.context)));
  } else if (r.property == "abspos-change" && i == 2) {
    auto p = first.grid_placement();
    if (p.external_containing_block) p.external_containing_block.reset();
    else {
      const Size size{b.values.at("host_width"), b.values.at("host_height")};
      if (!(size.width > 0 && size.height > 0)) throw std::runtime_error("invalid external block");
      p.external_containing_block = Rect{{}, size};
    }
    first.set_position(Position::absolute);
    first.set_grid_placement(std::move(p));
  } else {
    throw std::runtime_error("unknown absolute mutation");
  }
  (void)root.layout_grid({});
  return paint(root, images);
}

} // namespace grid_wpt
