#pragma once

#include "cgpui/ui/element_builder_core.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

namespace flex_nested_baseline_cases {

inline void run() {
  using namespace cgpui;
  auto tree = div().css_flex({.align_items=FlexAlign::baseline}).w(100)
      .child(div().css_flex({}).size(30, 40).child(div().size(10, 10)))
      .child(div().size(10, 20)).build();
  auto& row = dynamic_cast<FlexElement&>(*tree);
  const auto& inner = dynamic_cast<const FlexElement&>(*row.children()[0]);
  auto& leaf = dynamic_cast<StyledElement&>(*inner.children()[0]);
  const auto& peer = *row.children()[1];
  const auto check = [&](float height, float inner_y, float peer_y, float baseline) {
    const auto size = row.layout({}).size;
    if (size.height != height || inner.layout_bounds().value().origin.y != inner_y ||
        peer.layout_bounds().value().origin.y != peer_y || row.block_baseline(false) != baseline)
      throw std::runtime_error("nested flex baseline used missing or stale geometry");
  };
  // The 40px container contributes its child's baseline, not its own bottom.
  check(50, 10, 0, 20);
  check(50, 10, 0, 20);
  leaf.set_box_style(Style{}.with_preferred_size({10, 30}));
  check(40, 0, 10, 30);
  leaf.set_box_style(Style{}.with_preferred_size({10, 10}));
  check(50, 10, 0, 20);

  // Re-laying out each fixed child at placement would double the work per level.
  struct Counted final : FlexElement {
    using FlexElement::FlexElement;
    mutable int visits = 0;
    LayoutOutput layout(LayoutInput in) const override { ++visits; return FlexElement::layout(in); }
  };
  auto terminal = std::make_unique<Counted>(FlexStyle{});
  const auto& visits = terminal->visits;
  std::unique_ptr<FlexElement> chain = std::move(terminal);
  for (int i = 0; i < 6; ++i) {
    chain->set_box_style(Style{}.with_preferred_size({30, 40}));
    auto next = std::make_unique<FlexElement>(FlexStyle{.align_items=FlexAlign::baseline});
    next->append_child(std::move(chain));
    chain = std::move(next);
  }
  (void)chain->layout({});
  if (visits != 1) throw std::runtime_error("repeated nested baseline layout");
}

} // namespace flex_nested_baseline_cases
