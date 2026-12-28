#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_content.hpp"

#include <cmath>
#include <stdexcept>

namespace flex_content_cases {

inline void moved_text() {
  using namespace cgpui;
  for (bool css : {false, true}) {
    FlexElement source(FlexStyle{});
    source.append_text("B");
    auto item = source.remove_child(0);
    item->assign_id({83});
    const auto* identity = item.get();
    FlexElement dest(FlexDirection::row);
    dest.set_gap(20);
    if (css) {
      dest.set_css_style({});
      dest.append_text("  ");
    } else dest.append_text("A");
    dest.append_child(std::move(item));
    if (dest.children().size() != (css ? 1 : 2) || dest.children().back().get() != identity ||
        dest.children().back()->id().value != 83)
      throw std::runtime_error("transferring an independent anonymous item lost its identity");
    (void)dest.layout({});
    if (css) continue;
    const auto a = *dest.children()[0]->layout_bounds(), b = *dest.children()[1]->layout_bounds();
    if (std::abs(b.origin.x - a.origin.x - a.size.width - 20) > .02f)
      throw std::runtime_error("legacy transfer lost its gap");
  }
}

inline void mixed_space_joins() {
  using namespace cgpui;
  const auto pre = GridWhiteSpace::pre;
  for (bool left_first : {true, false}) for (bool leading : {true, false}) {
    FlexElement root(FlexStyle{});
    root.append_text("A", leading ? GridWhiteSpace::normal : pre);
    root.append_child(div().size(1, 1).build());
    root.append_text("  ", pre);
    root.append_child(div().size(2, 2).build());
    root.append_text("B", leading ? pre : GridWhiteSpace::normal);
    (void)root.remove_child(left_first ? 1 : 2);
    (void)root.remove_child(1);
    const auto text = [&](int i) { return dynamic_cast<const LabelElement&>(*root.children()[i]).text(); };
    if (root.children().size() != 2 || text(0) != (leading ? "A" : "A  ") ||
        text(1) != (leading ? "  B" : "B"))
      throw std::runtime_error("pre whitespace changed with separator removal order");
  }
}

} // namespace flex_content_cases
