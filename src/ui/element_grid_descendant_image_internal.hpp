#pragma once

#include "cgpui/ui/layout.hpp"

namespace cgpui {
class Element;

namespace grid_detail {

[[nodiscard]] bool has_ratio(const Element& item);
[[nodiscard]] LayoutOutput layout_grid_block_child(const Element& child, LayoutInput input,
                                                    const LayoutConstraints& block);

} // namespace grid_detail
} // namespace cgpui
