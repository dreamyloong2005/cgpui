#pragma once

#include "cgpui/ui/grid_fieldset.hpp"

namespace cgpui::grid_detail {

// Restore the outer border allowance where a CSS margin overrides it.
void project_fieldset_edges(const Element& element, EdgeSizes& used, const GridEdgeSizes& css);

} // namespace cgpui::grid_detail
