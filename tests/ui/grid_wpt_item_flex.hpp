#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace grid_wpt {

inline std::string item_flex(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes;
  if (r.kind != "reftest" || b.size() != 7 || !b[2].get("hidden") ||
      !b[3].get("hidden") || !b[5].get("scrollable_y"))
    throw std::runtime_error("expected a scrolling flex/grid tree");
  const auto attach = [&](Element& item, const Box& box) {
    configure(item, box, checked(parse_grid_placement(box.css, r.context)));
  };
  // A normal block's auto width fills the scrollport. Preserve its
  // authored height even when it exceeds the final viewport.
  auto style = style_for(b[6]);
  style.percentage_size.width = 100;
  style.min_size.height = style.preferred_size.height;
  auto port = std::make_unique<StyledElement>(style_for(b[5]), std::make_unique<StyledElement>(style));
  attach(*port, b[5]);
  auto inner = std::make_unique<GridElement>(checked(parse_grid_template(b[3].tracks, r.context)),
                                             StyleState{.base=style_for(b[3])});
  attach(*inner, b[3]);
  inner->children().push_back(std::make_unique<StyledElement>(style_for(b[4])));
  inner->children().push_back(std::move(port));
  const auto row = [&](const Box& box, AnyElement child) {
    auto flex = std::make_unique<FlexElement>(FlexDirection::row);
    flex->set_box_style(style_for(box));
    flex->set_align_items(AlignItems::stretch);
    flex->append_child(std::move(child));
    attach(*flex, box);
    return flex;
  };
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(b.front())});
  root.children().push_back(row(b[1], row(b[2], std::move(inner))));
  (void)root.layout_grid({.constraints={.max_size={800, 600}}});
  PaintList list;
  root.paint(list);
  if (list.commands().size() != 2) throw std::runtime_error("missing flex or block background");
  return paint_commands(list, {});
}

} // namespace grid_wpt
