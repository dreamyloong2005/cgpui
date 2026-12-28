#pragma once

#include "element_grid_layout_internal.hpp"

namespace cgpui::grid_detail {

[[nodiscard]] bool fit_auto_inline(LayoutInput&, const Element&, Size basis, bool width, ParentTracks*);
[[nodiscard]] bool needs_item_keywords(const GridPlacement& item);
[[nodiscard]] std::optional<Style> clear_keyword_axis(Style* style, bool width);
[[nodiscard]] float keyword_maximum(GridItemSizing keyword, float basis, float small, float large);
[[nodiscard]] const Style* apply_keyword_limits(const Style* base, LayoutConstraints keywords,
                                                 std::optional<Style>& copy);
[[nodiscard]] float area_minimum(GridAreaMinimum mode, float basis, float small, float large);
void set_content_minimum(Contribution& c, const Element& element, bool width);
// Only materialize a copy if the item overrides the style's outer limits.
[[nodiscard]] const Style* limited_style(const Element& item, Size basis,
                                         std::optional<Style>& resolved);
[[nodiscard]] std::optional<float> preferred_item_size(const GridPlacement& p, const Style& style,
                                                       bool width, float basis);
[[nodiscard]] bool percentage_item_size(const GridPlacement& p, const Style& style, bool width);
[[nodiscard]] bool transfers_width(const GridPlacement& p, const Style& style);
// Isolate a negative margin sum during an intrinsic measurement, then
// restore it before choosing the nonnegative layout rectangle.
[[nodiscard]] float isolate_signed_margin(Style* style, bool width);
void trim_signed_margin(EdgeSizes& margin, bool width, bool reverse, float extent);

} // namespace cgpui::grid_detail
