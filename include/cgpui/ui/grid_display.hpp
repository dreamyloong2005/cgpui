#pragma once

#include "cgpui/ui/grid_css.hpp"

#include <span>
#include <string>
#include <string_view>

namespace cgpui {

// CSS Grid §6.1: compute display from display/float declarations when the
// nearest non-contents ancestor is grid or inline-grid. This conversion
// precedes anonymous box generation; it does not construct a box tree.
// Inherit/revert require a parent cascade and must be resolved by the caller.
[[nodiscard]] Result<std::string> grid_item_display(std::string_view declarations);

// CSS Sizing §3.2: pass display/float declarations from root to item,
// and the item's size declarations separately. Does not force layout.
[[nodiscard]] Result<std::string> grid_item_resolved_minimum(
    std::span<const std::string_view> display_path, GridCssRule item, std::string_view property);

} // namespace cgpui
