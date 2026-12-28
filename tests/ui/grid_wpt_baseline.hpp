#pragma once

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <stdexcept>

namespace grid_wpt {

// A single horizontal, non-shrinking flex line with two baseline-aligned
// children. The reference is measured independently of the Grid, and the
// Grid must actually export a baseline (no synthesized fallback).
inline void layout_baseline_pair(cgpui::GridElement& host, bool text_control = false) {
  const auto& children = host.children();
  if (children.size() != 2) throw std::runtime_error("expected a baseline pair");
  const auto* reference = dynamic_cast<const cgpui::GridIntrinsicMeasurement*>(children[0].get());
  const auto* grid = dynamic_cast<const cgpui::GridElement*>(children[1].get());
  const auto* control = dynamic_cast<const cgpui::GridIntrinsicMeasurement*>(children[1].get());
  if (!reference || (text_control ? (!control || grid) : !grid))
    throw std::runtime_error("expected a text reference and a grid or text control");
  const cgpui::LayoutInput input{};
  const auto text = children[0]->layout(input).size;
  const auto size = children[1]->layout(input).size;
  const auto a = reference->grid_baseline(text, input.scale, false, false);
  const auto b = grid ? grid->block_baseline() : control->grid_baseline(size, input.scale, false, false);
  if (!a || !b) throw std::runtime_error("missing exported baseline");
  const float ascent = std::max(*a, *b);
  const float descent = std::max(text.height - *a, size.height - *b);
  children[0]->place_layout({{0, ascent - *a}, text});
  children[1]->place_layout({{text.width, ascent - *b}, size});
  host.set_layout_bounds({.size = {text.width + size.width, ascent + descent}});
}

} // namespace grid_wpt
