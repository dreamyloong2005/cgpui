#pragma once

#include "element_grid_layout_internal.hpp"

namespace cgpui::grid_detail {

[[nodiscard]] std::optional<float> empty_positioned_size(const Element&, Size area, bool width,
                                                         GridAlign, bool both, float room);

void fit_positioned_item(const Layout& layout, const Element& item, LayoutInput& input,
                         ParentTracks& parent, Size area, GridEdgeFlags insets,
                         GridAlign x, GridAlign y);

} // namespace cgpui::grid_detail
