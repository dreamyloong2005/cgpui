#pragma once

#include "cgpui/ui/element_core.hpp"

namespace cgpui {

[[nodiscard]] LayoutConstraints flex_stretch_constraints(
    const Element& child, bool row, const Style& parent, LayoutConstraints constraints);

void flex_stretch_size(const Element& child, bool row, Size& size, float cross);
void flex_clamp_main(const Element& child, bool row, Size& size);

} // namespace cgpui
