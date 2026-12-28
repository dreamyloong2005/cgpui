#pragma once

#include "element_grid_model_internal.hpp"

namespace cgpui::grid_detail {

// Plain block stacks only. A Grid or Flex subclass owns its own item order.
const StyledElement* break_stack(const Element&);
void block_edges(GridLayout&, const Element&, GridItemBreaks range, const WrapperBreaks*);
void capture_block_flow(struct FragmentSources&, const Element&, const WrapperBreaks*, bool reversed);

} // namespace cgpui::grid_detail
