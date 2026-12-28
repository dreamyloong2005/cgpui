#include "cgpui/ui/grid_template.hpp"

namespace cgpui {

bool GridTemplate::used_rtl() const {
  return grid_used_rtl(writing_mode, text_orientation, rtl);
}

bool GridTemplate::axis_reversed(bool columns_axis) const {
  return columns_axis ? grid_inline_reversed(writing_mode, used_rtl()) : grid_block_reversed(writing_mode);
}

} // namespace cgpui
