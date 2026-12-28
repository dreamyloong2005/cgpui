#pragma once

#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/grid_flex_item.hpp"

namespace grid_wpt {

// Empty, undecorated Grid with a definite inline flex basis. Its min-content
// measurement must count auto-repeats with the preferred width suppressed.
inline float empty_grid_minimum(const Request& r, const Box& box, float available) {
  using namespace cgpui;
  if (box.tracks.empty() || box.get("child_count", -1) != 0)
    throw std::runtime_error("expected an empty grid flex item");
  auto tracks = checked(parse_grid_template(box.tracks, r.context));
  tracks.inline_sizing = GridSizing::min_content;
  GridElement probe(std::move(tracks));
  auto p = checked(parse_grid_placement(box.css, r.context));
  const float preferred = box.get("width", available * box.get("width_percent") / 100);
  p.limits.width = GridItemLimit{preferred};
  return checked(grid_flex_hypothetical_size(
      p, GridFlexAxis::width, 0, probe.layout({}).size.width));
}

// A fixed flex basis is NOT a specified height. Measure the content
// suggestion at the stretched width, then let CSS Flexbox §4.5 decide
// whether the item's computed overflow permits this automatic minimum.
inline void apply_column_basis(Box& item, const cgpui::Element& probe, float width) {
  using namespace cgpui;
  LayoutInput input;
  input.constraints.min_size.width = input.constraints.max_size.width = width;
  const float inset = item.get("border_top") + item.get("border_bottom");
  const float content = probe.layout(input).size.height - inset;
  item.values["min_height"] = inset + checked(grid_flex_hypothetical_size(
      probe.grid_placement(), GridFlexAxis::height, 0, content));
  item.values["height"] = item.get("fixed_basis");
}

inline std::string flex_diagram(Request r,
    cgpui::AnyElement (*build)(const Request&, std::size_t&, Images&)) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 2)
    throw std::runtime_error("incomplete flex paint tree");
  const auto& b = r.boxes.front();
  FlexElement root(b.get("column") ? FlexDirection::column : FlexDirection::row);
  auto style = style_for(b);
  // StackBox uses padding for the full distance to the content edge.
  style.padding.top += style.border_width.top;
  style.padding.right += style.border_width.right;
  style.padding.bottom += style.border_width.bottom;
  style.padding.left += style.border_width.left;
  root.set_box_style(style);
  root.set_align_items(AlignItems::stretch);
  root.set_gap(b.get("main_gap"));
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) {
    auto& item = r.boxes[i];
    if (item.get("probe_auto_min"))
      item.values["min_width"] = empty_grid_minimum(r, item, b.get("width"));
    if (item.values.contains("fixed_basis")) {
      if (!b.get("column") || item.get("child_count") != 1)
        throw std::runtime_error("unexpected column basis");
      auto probe_index = i;
      Images empty;
      auto probe = build(r, probe_index, empty);
      apply_column_basis(item, *probe, b.get("width"));
    }
    auto child = build(r, i, images);
    child->set_flex_grow(item.get("flex_grow"));
    child->set_flex_shrink(item.get("flex_shrink", 1));
    root.append_child(std::move(child));
  }
  (void)root.layout({});
  PaintList list;
  root.paint(list);
  return paint_commands(list, images);
}

} // namespace grid_wpt
