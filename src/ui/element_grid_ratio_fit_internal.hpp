#pragma once

#include "element_grid_layout_internal.hpp"

namespace cgpui::grid_detail {

void fit_normal_ratio(LayoutConstraints& limits, const GridTemplate& grid, const Element& item,
                      Size basis, bool& stretch_x, bool& stretch_y);

// A value means the auto/auto fit was handled. True when a child probe
// may have overwritten previously measured layout bounds.
[[nodiscard]] std::optional<bool> fit_ratio_item(LayoutInput& input, const Element& item, Size basis,
                                                 bool horizontal, ParentTracks& parent);
void finish_ratio_fit(LayoutConstraints& limits, const Element& item, const Style& style,
                      EdgeSizes insets, Size natural, bool horizontal);

} // namespace cgpui::grid_detail
