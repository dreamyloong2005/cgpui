#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

#include <array>
#include <stdexcept>

namespace float_cases {
using namespace cgpui;

using Bounds = std::array<float, 4>;

inline Bounds positioned(Style panel, bool clear, bool both_sides = false) {
  FlexElement viewport(FlexStyle{});
  viewport.set_box_style(Style{.preferred_size={300, 0}});
  auto block = std::make_unique<StyledElement>(Style{.preferred_size={300, 0}});
  auto& items = block->children();
  items.push_back(std::make_unique<StyledElement>(Style{.preferred_size={100, 20}}));
  items.back()->set_flex_item({.float_left=true});
  if (both_sides) {
    items.push_back(std::make_unique<StyledElement>(Style{.preferred_size={80, 50}}));
    items.back()->set_flex_item({.float_right=true});
  }
  auto host = std::make_unique<FlexElement>(FlexStyle{});
  host->set_flex_item({.clear_both=clear});
  host->set_box_style(panel);
  auto inside = std::make_unique<StyledElement>(Style{.preferred_size={40, 25}});
  inside->set_flex_item({.float_right=true, .clear_both=true});
  const auto* first = inside.get();
  host->append_child(std::move(inside));
  const auto* row = host.get();
  items.push_back(std::move(host));
  viewport.append_child(std::move(block));
  (void)viewport.layout({});
  const auto result = row->layout_bounds().value();
  const auto p = first->layout_bounds()->origin;
  if (result.origin.x != p.x || result.origin.y != p.y)
    throw std::runtime_error("float and clear must be ignored on the direct flex item");
  return {result.origin.x, result.origin.y, result.size.width, result.size.height};
}

inline void exclusion() {
  if (positioned({}, false) != Bounds{100, 0, 200, 25} ||
      positioned({}, true) != Bounds{0, 20, 300, 25})
    throw std::runtime_error("normal-flow clearance or automatic available space");
  if (positioned(Style{.percentage_size={.width=80.f}}, false) != Bounds{0, 20, 240, 25})
    throw std::runtime_error("resolve percentages before testing float intrusion");
  if (positioned(Style{.preferred_size={180, 0}, .margin={.left=-100}}, false) != Bounds{100, 0, 180, 25})
    throw std::runtime_error("the flex border box must not overlap a float");
  if (positioned(Style{.preferred_size={180, 0}}, false, true) != Bounds{0, 20, 180, 25})
    throw std::runtime_error("move to the first band wide enough, not below every float");
}

} // namespace float_cases
