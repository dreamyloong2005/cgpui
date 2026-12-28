#pragma once

#include "element_flex_css_internal.hpp"

namespace cgpui::flex_detail {

// Resolve cyclic item edges once the container's intrinsic inline size is frozen.
void resolve_cyclic_edges(std::span<Item> items, const Context& ctx, float inline_size, bool intrinsic);
bool depends_on_inline_size(const Item& item, bool horizontal);

} // namespace cgpui::flex_detail
