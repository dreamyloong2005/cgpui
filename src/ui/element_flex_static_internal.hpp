#pragma once

#include "element_flex_css_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] Axes containing_axes(const Context& ctx);
[[nodiscard]] float static_margin_start(const Context& ctx, const Element& child, Axis axis, float outer);

} // namespace cgpui::flex_detail
