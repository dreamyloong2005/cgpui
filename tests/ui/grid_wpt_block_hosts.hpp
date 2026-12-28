#pragma once

#include "grid_wpt_style.hpp"
#include "grid_wpt_relative_item.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

namespace grid_wpt {

// Exactly one empty, undecorated percentage-dependent block. It contributes
// zero to intrinsic sizing on both axes. Only a definite allocation by Grid
// (or the item's own assigned size) gives it a nonzero percentage basis.
class PercentHost final : public cgpui::StyledElement {
 public:
  using cgpui::StyledElement::StyledElement;

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    input.constraints.max_size = input.constraints.min_size;
    return StyledElement::layout(input);
  }
};

// In-flow offsets resolve against the final stretched containing block,
// not the constrained leaf's height or its grid ancestor's track size.
class RelativeHost final : public cgpui::StyledElement {
 public:
  using cgpui::StyledElement::StyledElement;
  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto box = StyledElement::layout(input);
    auto& leaf = *children().front();
    leaf.offset_layout(cgpui::grid_relative_offset(leaf, box.size));
    return box;
  }
};

template <class Next>
cgpui::AnyElement block_host(const Box& child, Next next) {
  using namespace cgpui;
  if (child.get("item_position_host")) return relative_item(child, next);
  const auto count = child.get("child_count");
  const bool block = child.get("block_anchor") != 0;
  const bool text = child.get("inline_anchor") != 0;
  if (child.get("block_grid_host")) {
    if (count != 1 || block || text || !(child.get("width") > 0))
      throw std::runtime_error("expected a definite-width block");
    auto grid = next();
    if (!dynamic_cast<GridElement*>(grid.get()) || grid->position() != Position::relative)
      throw std::runtime_error("expected one normal-flow Grid child");
    return std::make_unique<StyledElement>(style_for(child), std::move(grid));
  }
  if (child.get("relative_host")) {
    auto leaf = next();
    if (count != 1 || block || text || leaf->position() != Position::relative)
      throw std::runtime_error("expected one in-flow relative child");
    return std::make_unique<RelativeHost>(style_for(child), std::move(leaf));
  }
  if (child.get("percent_host")) {
    if (count != 1 || block || text || child.values.contains("max_content"))
      throw std::runtime_error("expected one percentage-dependent child");
    auto leaf = next();
    if (const auto* image = dynamic_cast<const ImageElement*>(leaf.get()); image &&
        image->style_state().base.percentage_size.height && child.values.contains("height_percent") &&
        leaf->position() == Position::relative)
      return std::make_unique<StyledElement>(style_for(child), std::move(leaf));
    const auto* box = dynamic_cast<const StyledElement*>(leaf.get());
    if (!box || leaf->position() != Position::relative || !box->children().empty() ||
        !box->style().percentage_size.width || !box->style().percentage_size.height)
      throw std::runtime_error("expected simple percentage child");
    return std::make_unique<PercentHost>(style_for(child), std::move(leaf));
  }
  if (count < 1 || child.get("vertical") || block == text ||
      (text && (!child.get("line_height") || count != 1)) ||
      (block && (child.get("line_height") != 0 || child.get("max_content")) !=
                     child.values.contains("word_0")))
    throw std::runtime_error("expected positioned descendants in a horizontal host");
  auto node = std::make_unique<AhemBox>(child, style_for(child));
  for (int j = 0; j < count; ++j) {
    auto descendant = next();
    if (descendant->position() != Position::absolute)
      throw std::runtime_error("positioning host requires an absolute child");
    node->children().push_back(std::move(descendant));
  }
  return node;
}
} // namespace grid_wpt
