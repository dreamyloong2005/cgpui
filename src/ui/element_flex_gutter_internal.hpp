#pragma once

#include "element_flex_css_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] float reserve_gutter(float& size, Dimension& dimension, Axis axis, Size gutters,
                                   LayoutConstraints& limits);

} // namespace cgpui::flex_detail
