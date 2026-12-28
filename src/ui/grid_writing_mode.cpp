#include "cgpui/ui/grid_writing_mode.hpp"

namespace cgpui {

bool grid_vertical_typography(GridWritingMode mode) {
  return mode == GridWritingMode::vertical_rl || mode == GridWritingMode::vertical_lr;
}

bool grid_used_rtl(GridWritingMode mode, GridTextOrientation orientation, bool rtl) {
  return rtl && !(grid_vertical_typography(mode) && orientation == GridTextOrientation::upright);
}

bool grid_inline_reversed(GridWritingMode mode, bool used_rtl) {
  return used_rtl != (mode == GridWritingMode::sideways_lr);
}

bool grid_inline_reversed(GridWritingMode mode, GridTextOrientation orientation, bool rtl) {
  return grid_inline_reversed(mode, grid_used_rtl(mode, orientation, rtl));
}

bool grid_block_reversed(GridWritingMode mode) {
  return mode == GridWritingMode::vertical_rl || mode == GridWritingMode::sideways_rl;
}

} // namespace cgpui
