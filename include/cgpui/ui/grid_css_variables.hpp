#pragma once

#include "cgpui/ui/grid_css.hpp"

namespace cgpui {

// Parse a container in an already cascaded numeric custom-property context.
// Bindings are declarations such as "--size:60px;--count:3". Only a single
// number, dimension or percentage token per value and direct var(--name)
// references are accepted. Names are case-sensitive. This does not handle
// selectors, fallback lists, nested references or custom-property cascade.
[[nodiscard]] Result<GridTemplate> parse_grid_bound_template(
    std::string_view declarations, std::string_view bindings, GridCssContext context = {});

} // namespace cgpui
