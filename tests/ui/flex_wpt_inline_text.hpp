#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "grid_wpt_ahem.hpp"

#include <cmath>
#include <stdexcept>

namespace flex_wpt {

// Single text run followed by a baseline-aligned atomic inline. The native
// flex container exports the baseline used by the surrounding line.
inline std::optional<cgpui::LayoutOutput> text_line(const cgpui::StyledElement& line, cgpui::LayoutInput input) {
  using namespace cgpui;
  const auto& children = line.children();
  if (children.size() != 2 || children[0]->flex_item().inline_block) return {};
  const auto* run = dynamic_cast<const grid_wpt::AhemBox*>(children[0].get());
  if (!run) return {};
  const auto& atom = *children[1];
  const auto* block = dynamic_cast<const StyledElement*>(&atom);
  const auto* flex = dynamic_cast<const FlexElement*>(&atom);
  if (block && atom.flex_item().inline_block && block->children().size() == 1)
    flex = dynamic_cast<const FlexElement*>(block->children()[0].get());
  if (!flex || flex->css_style()->inline_flex == (block != nullptr))
    throw std::runtime_error("unsupported inline atom");
  const auto& style = line.style();
  const auto& b = style.border_width;
  const float width = style.preferred_size.width > 0 ? style.preferred_size.width : input.constraints.max_size.width;
  input.constraints = {};
  const auto prefix = run->layout(input).size;
  const auto size = flex->layout(input).size;
  if (!std::isfinite(width) || prefix.width + size.width > width)
    throw std::runtime_error("requires a second inline line");
  // The undecorated inline-block contains exactly one flex box. Its
  // baseline comes from the last line rather than the inline-flex first.
  const auto baseline = flex->block_baseline(block != nullptr);
  const auto text = run->grid_baseline(prefix, input.scale, false, false);
  if (!baseline || !text) throw std::runtime_error("missing inline baseline");
  const auto ascent = std::max(*text, *baseline);
  const auto descent = std::max(prefix.height - *text, size.height - *baseline);
  run->place_layout({{b.left, b.top + ascent - *text}, prefix});
  if (block) block->set_layout_bounds({.size=size});
  atom.place_layout({{b.left + prefix.width, b.top + ascent - *baseline}, size});
  const Size outer{width + b.left + b.right, ascent + descent + b.top + b.bottom};
  line.set_layout_bounds({.size=outer});
  return LayoutOutput{.size=outer};
}

} // namespace flex_wpt
