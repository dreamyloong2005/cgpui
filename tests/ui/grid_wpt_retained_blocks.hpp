#pragma once

#include "grid_wpt_item_text.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace grid_wpt {

inline void reveal_block(const Request& r, cgpui::GridElement& grid) {
  using namespace cgpui;
  if (r.boxes.size() < 3) throw std::runtime_error("missing retained block ancestors");
  StyledElement* parent = &grid;
  for (std::size_t i = 1; i + 1 < r.boxes.size(); ++i) {
    auto child = std::make_unique<StyledElement>(style_for(r.boxes[i]));
    auto* next = child.get();
    parent->children().push_back(std::move(child));
    parent = next;
  }
  const auto first = grid.layout_grid({});
  const auto& frame = r.boxes.front();
  const float padding = frame.get("next_padding");
  if (padding) grid.set_inline_style(StyleOverlay{}.with_padding({0, 0, padding, 0}));
  else if (first.columns.resolved_css().empty()) throw std::runtime_error("missing used columns");
  const auto second = grid.layout_grid({});
  if (!parent->layout_bounds() || first.box.size.height + padding != second.box.size.height)
    throw std::runtime_error("missing second layout flush");
  parent->children().push_back(std::make_unique<StyledElement>(style_for(r.boxes.back())));
}

inline void split_anonymous(const Request& r, cgpui::GridElement& grid) {
  using namespace cgpui;
  const auto split = r.boxes.front().get("split");
  if (r.boxes.size() != 2 || !(split > 0 && split < r.to.size() && std::floor(split) == split))
    throw std::runtime_error("invalid splitText offset");
  std::vector<GridContent> content;
  content.emplace_back(r.to);
  grid.children() = checked(make_grid_items(std::move(content), anonymous_run));
  (void)grid.layout_grid({});
  if (grid.children().size() != 1 || !grid.children().front()->layout_bounds())
    throw std::runtime_error("missing initial anonymous text");
  // Keep the prefix as a text node. Only the native anonymous-item
  // generator decides if it still occupies a track after replacement.
  std::vector<GridContent> edited;
  edited.emplace_back(r.to.substr(0, static_cast<std::size_t>(split)));
  edited.emplace_back(std::make_unique<StyledElement>(style_for(r.boxes.back())));
  grid.children() = checked(make_grid_items(std::move(edited), anonymous_run));
  if (grid.children().size() != 1)
    throw std::runtime_error("unexpected anonymous item after reattachment");
}

inline std::string retained_blocks(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  auto tracks = checked(parse_grid_template(r.css, r.context));
  if (r.underlying == "flex-start") {
    if (r.boxes.size() != 3) throw std::runtime_error("invalid flex alignment tree");
    FlexElement host(FlexDirection::row);
    host.set_box_style(style_for(b));
    host.set_align_items(AlignItems::stretch);
    auto grid = std::make_unique<GridElement>(tracks, StyleState{.base=style_for(r.boxes[1])});
    grid->set_flex_grow(r.boxes[1].get("flex_grow"));
    grid->children().push_back(std::make_unique<StyledElement>(style_for(r.boxes.back())));
    const auto& leaf = *grid->children().front();
    host.append_child(std::move(grid));
    (void)host.layout({});
    if (leaf.layout_bounds().value().size.height != b.get("height"))
      throw std::runtime_error("unstretched initial flex child");
    host.set_align_items(AlignItems::start);
    (void)host.layout({});
    PaintList list;
    host.paint(list);
    return paint_commands(list, {});
  }
  if (r.underlying == "offset") {
    if (r.boxes.size() != 2 || r.to.empty()) throw std::runtime_error("invalid relative shift");
    // The single, stretched block fills the viewport's content width.
    GridElement host(GridTemplate::css(), {.base=Style{}.with_preferred_size({b.get("available_width"), 0})});
    auto grid = std::make_unique<GridElement>(tracks);
    grid->children().push_back(std::make_unique<StyledElement>(style_for(r.boxes.back())));
    auto& item = *grid;
    item.set_grid_placement(checked(parse_grid_placement("top:" + std::to_string(b.get("initial_top")) + "px")));
    host.children().push_back(std::move(grid));
    (void)host.layout_grid({});
    if (item.layout_bounds().value().origin.y != b.get("initial_top"))
      throw std::runtime_error("missing initial relative shift");
    item.set_grid_placement(checked(parse_grid_placement(r.to)));
    (void)host.layout_grid({});
    return paint(host);
  }
  GridElement grid(tracks, {.base=style_for(b)});
  if (r.underlying == "reveal") reveal_block(r, grid);
  else if (r.underlying == "split") split_anonymous(r, grid);
  else throw std::runtime_error("unknown retained block edit");
  (void)grid.layout_grid({});
  return paint(grid);
}

} // namespace grid_wpt
