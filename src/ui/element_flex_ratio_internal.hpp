#pragma once

#include "element_flex_css_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] bool auto_minimum(const Element&, const Style&, const FlexItem&, bool width);
[[nodiscard]] float ratio_cross(const Item&, const Context&);

} // namespace cgpui::flex_detail
