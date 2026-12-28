#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/flex_css.hpp"
#include "cgpui/ui/flex_fragment.hpp"

#include <stdexcept>

namespace flex_fragment_checks {

inline void anonymous() {
  using namespace cgpui;
  FlexElement root(parse_flex_style("display:-webkit-box").value());
  root.set_box_style(Style{}.with_preferred_size({40, 8}));
  auto wrapper = std::make_unique<StyledElement>(Style{});
  auto* retained = wrapper.get();
  wrapper->children().push_back(std::make_unique<FixedSizeElement>(Size{10, 24}));
  root.append_child(std::move(wrapper));
  (void)root.layout({});
  const auto parts = flex_fragments(root, 8, 8).value();
  if (parts.size() != 3 || parts.back().block_offset != 16)
    throw std::runtime_error("overflowing line in stretched anonymous wrapper was not fragmented");
  retained->set_box_style(Style{}.with_overflow(Overflow::hidden));
  (void)root.layout({});
  if (flex_fragments(root, 8, 8).value().size() != 1)
    throw std::runtime_error("hidden nested content leaked into continuations");
  retained->set_box_style(Style{});
  retained->children().front()->set_position(Position::absolute);
  (void)root.layout({});
  if (flex_fragments(root, 8, 8).value().size() != 1)
    throw std::runtime_error("out-of-flow frame leaked into continuations");
}

} // namespace flex_fragment_checks
