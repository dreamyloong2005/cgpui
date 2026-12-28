#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <stdexcept>

namespace ratio_cases {
using namespace cgpui;

class Words final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Words() : StyledElement(Style{}) {}
  float grid_min_content_width(DpiScale) const override { return 40; }
  LayoutOutput layout(LayoutInput input) const override {
    return {.size=constrain_size({90, 10}, input.constraints)};
  }
};

inline void max_content() {
  for (bool scrollable : {false, true}) {
    FlexElement root(FlexStyle{});
    root.set_box_style(Style{.preferred_size={300, 0}});
    auto run = std::make_unique<Words>();
    run->set_box_style(Style{.preferred_size={0, 20}});
    GridPlacement size;
    size.aspect_ratio = GridAspectRatio{1, 1};
    size.scrollable_x = scrollable;
    run->set_grid_placement(size);
    auto parent = std::make_unique<StyledElement>(Style{}, std::move(run));
    GridPlacement fit;
    fit.limits.width_keyword = GridItemSizing::max_content;
    parent->set_grid_placement(fit);
    const auto* shrink = parent.get();
    auto body = std::make_unique<StyledElement>(Style{.preferred_size={300, 0}}, std::move(parent));
    root.append_child(std::move(body));
    (void)root.layout({});
    if (shrink->layout_bounds()->size.width != (scrollable ? 20.f : 40.f))
      throw std::runtime_error("ratio-derived width must honor the non-scrollable content minimum");
  }
}

} // namespace ratio_cases
