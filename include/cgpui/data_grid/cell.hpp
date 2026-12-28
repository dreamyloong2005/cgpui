#pragma once

#include "cgpui/data_grid/source.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <functional>
#include <string_view>

namespace cgpui {

struct GridCell {
  GridKey key;
  Rect bounds; // Original (unclipped) cell. The grid applies the visible clip.
  std::string_view text;
  bool selected;
  bool read_only;
};

// Return true to replace the default label. The grid still paints selection,
// focus and borders. All inputs are borrowed for the duration of the call.
using GridCellPainter = std::function<bool(PaintList&, const GridCell&, const WorkbenchTheme&)>;

} // namespace cgpui
