#pragma once

#include "element_flex_css_internal.hpp"

namespace cgpui::flex_detail {

struct RootBox {
  Dimension main, cross;
  EdgeSizes padding;
};

[[nodiscard]] RootBox root_box(const FlexElement&, const LayoutInput&, Axis main, Axis cross);
[[nodiscard]] std::optional<FlexStyle> grid_distribution(const FlexElement&,
    const grid_detail::ParentTracks*, Axis main, Axis cross);

} // namespace cgpui::flex_detail
