#pragma once

namespace cgpui {

enum class GridWritingMode { horizontal_tb, vertical_lr, vertical_rl, sideways_lr, sideways_rl };
enum class GridTextOrientation { mixed, upright, sideways };

// Writing Modes §5.1: vertical upright text forces a top-to-bottom
// inline axis, but direction still inherits its computed value.
[[nodiscard]] bool grid_used_rtl(GridWritingMode mode, GridTextOrientation orientation, bool rtl);
// A reversed axis starts on the right or at the bottom. In sideways-lr
// the line-left edge is the bottom, even with direction:ltr.
[[nodiscard]] bool grid_inline_reversed(GridWritingMode mode, bool used_rtl);
[[nodiscard]] bool grid_inline_reversed(GridWritingMode mode, GridTextOrientation orientation, bool rtl);
[[nodiscard]] bool grid_block_reversed(GridWritingMode mode);
[[nodiscard]] bool grid_vertical_typography(GridWritingMode mode);

} // namespace cgpui
