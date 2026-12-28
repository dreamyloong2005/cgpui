#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_css.hpp"

#include <stdexcept>

namespace intrinsic_gap_cases {
using namespace cgpui;

inline void run() {
  for (bool vertical : {false, true}) {
    auto css = parse_flex_style("gap:max(8px,25%)").value();
    css.writing_mode = vertical ? FlexWritingMode::vertical_lr : FlexWritingMode::horizontal_tb;
    auto pair = [&] {
      return div().css_flex(css).child(div().size(20,20).flex_shrink(0))
          .child(div().size(20,20).flex_shrink(0));
    };
    auto nested = div().css_flex(css).child(pair()).build();
    const auto outer = nested->layout({}).size;
    const auto& inner = dynamic_cast<const FlexElement&>(*nested).children().front();
    const auto end = dynamic_cast<const FlexElement&>(*inner).children().back()->layout_bounds()->origin;
    // Intrinsic gap = max(8,0). Final gap = max(8,25% of 48).
    if ((vertical ? outer.height : outer.width) != 48 || (vertical ? end.y : end.x) != 32)
      throw std::runtime_error("nested intrinsic gap must retain its fixed minimum");

    auto capped = pair().size(10,10).build();
    GridPlacement p;
    (vertical ? p.limits.min_height_min_content : p.limits.min_width_min_content) = true;
    capped->set_grid_placement(p);
    const auto lower = capped->layout({}).size;
    if ((vertical ? lower.height : lower.width) != 48)
      throw std::runtime_error("intrinsic minimum must account for the calculated gap");
  }
}
} // namespace intrinsic_gap_cases
