#pragma once

#include "grid_wpt_bounds.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace grid_wpt {

// The outer relative flex box is the containing block. All four insets
// are auto: the static position is that of the sole, empty inner flex
// child. Keep both formatting contexts across Grid's intrinsic passes.
inline std::string crash_nested_flex(const Request& r) {
  using namespace cgpui;
  if (r.boxes.size() != 4 || !r.boxes[0].get("relative_flex") || !r.boxes[1].get("block_anchor") ||
      !r.boxes[2].get("flex_host") || !r.boxes[3].get("absolute") ||
      r.boxes[1].get("child_count") != 1 || r.boxes[2].get("child_count") != 1)
    throw std::runtime_error("incomplete Grid between flex containers");
  FlexElement outer(FlexDirection::row);
  outer.set_position(Position::relative);
  outer.set_box_style(style_for(r.boxes[0]));
  auto grid = std::make_unique<GridElement>(checked(parse_grid_template(r.css, r.context)));
  auto inner = std::make_unique<FlexElement>(FlexDirection::row);
  auto leaf = std::make_unique<StyledElement>(style_for(r.boxes[3]));
  configure(*leaf, r.boxes[3], {});
  const auto* absolute = leaf.get();
  inner->append_child(std::move(leaf));
  grid->children().push_back(std::make_unique<StyledElement>(Style{}, std::move(inner)));
  outer.append_child(std::move(grid));
  (void)outer.layout({});
  if (!absolute->layout_bounds() || absolute->position() != Position::absolute)
    throw std::runtime_error("unmeasured flex positioned descendant");
  return {};
}

// Mutations must act on the very same grid and retained children after
// the initial layout flush. Rebuilding independent snapshots would miss
// stale placement, reused bounds and invalidated out-of-flow descendants.
inline std::string crash_grid_reflow(const Request& r, cgpui::GridElement& root,
    cgpui::AnyElement (*build)(const Request&, std::size_t&, Images&)) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  Images images;
  LayoutInput input;
  if (b.values.contains("available_width")) input.constraints.max_size.width = b.get("available_width");
  std::size_t i = 1;
  auto& children = root.children();
  const auto add = [&] {
    const auto& n = r.boxes.at(i);
    auto child = build(r, i, images);
    if (n.get("fixed")) child->set_position(Position::fixed);
    children.push_back(std::move(child));
  };
  while (i < r.boxes.size() && children.size() < b.get("initial_count")) add();
  if (children.empty() || children.size() != b.get("initial_count"))
    throw std::runtime_error("incomplete Grid crash tree");
  const auto first = root.layout_grid(input);
  if (r.underlying == "resize") {
    const auto width = b.get("next_width", -1);
    if (width < 0 || first.box.size.width != b.get("available_width"))
      throw std::runtime_error("invalid Grid reflow width");
    input.constraints.max_size.width = width;
  } else if (r.underlying == "replace-last" || r.underlying == "append") {
    if (i == r.boxes.size()) throw std::runtime_error("missing new Grid children");
    if (r.underlying == "replace-last") children.pop_back();
    while (i < r.boxes.size()) add();
  } else if (r.underlying == "placement") {
    if (children.size() != 1 || r.to.empty()) throw std::runtime_error("ambiguous Grid style target");
    configure(*children.front(), r.boxes[1],
              checked(parse_grid_placement(r.boxes[1].css + ";" + r.to, r.context)));
  } else if (r.underlying != "flush") {
    throw std::runtime_error("unreviewed Grid reflow");
  }
  if (i != r.boxes.size()) throw std::runtime_error("unexpected extra Grid boxes");
  if (r.underlying != "flush") {
    const auto final = root.layout_grid(input);
    if (r.underlying == "resize" && (final.box.size.width != b.get("next_width") ||
        final.columns.sizes.size() >= first.columns.sizes.size()))
      throw std::runtime_error("auto-fit tracks did not shrink");
  }
  return measured_bounds(root);
}

} // namespace grid_wpt
