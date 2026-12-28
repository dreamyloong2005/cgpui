#pragma once

#include "grid_wpt_abspos.hpp"
#include "grid_wpt_bounds.hpp"
#include "cgpui/ui/grid_content.hpp"

namespace grid_wpt {

inline std::string item_frame(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != (r.property == "item-subblock" ? 4u : 2u))
    throw std::runtime_error("invalid Grid item frame");
  const auto& frame = r.boxes.front();
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(frame)});
  configure(root, frame, {});
  Images images;
  if (r.property == "item-subblock") {
    auto leaf = style_for(r.boxes[2]);
    if (!leaf.percentage_size.height || !(r.boxes[1].get("min_height") > 0))
      throw std::runtime_error("missing percentage descendant");
    // In this undecorated normal block, auto inline size fills the parent.
    // Its block percentage resolves only when Grid assigns the item's size.
    leaf.percentage_size.width = 100;
    auto first = std::make_unique<StyledElement>(style_for(r.boxes[1]), std::make_unique<StyledElement>(leaf));
    configure(*first, r.boxes[1], checked(parse_grid_placement(r.boxes[1].css, r.context)));
    root.children().push_back(std::move(first));
    std::size_t i = 3;
    root.children().push_back(build_item(r, i, images));
    (void)root.layout_grid({});
    return paint(root);
  }
  std::size_t i = 1;
  auto item = build_item(r, i, images);
  if (r.property == "item-outline") {
    root.children().push_back(std::move(item));
    (void)root.layout_grid({});
    root.offset_layout({frame.values.at("shift_x"), frame.values.at("shift_y")});
    PaintList list;
    root.paint(list);
    outline(list, root, frame);
    return paint_commands(list, images);
  }
  if (r.property != "item-space" || r.underlying.empty() || r.to.empty() || !frame.values.contains("pre"))
    throw std::runtime_error("missing whitespace text runs");
  std::vector<GridContent> content;
  content.emplace_back(r.underlying);
  content.emplace_back(std::move(item));
  content.emplace_back(r.to);
  const auto mode = frame.get("pre") ? GridWhiteSpace::pre : GridWhiteSpace::normal;
  root.children() = checked(make_grid_items(std::move(content), {}, mode));
  const auto state = root.layout_grid({});
  if (root.children().size() != 1 || state.rows.sizes.size() != 1)
    throw std::runtime_error("unexpected anonymous whitespace items");
  return measured_bounds(root) + "|" + paint(root, images);
}

} // namespace grid_wpt
