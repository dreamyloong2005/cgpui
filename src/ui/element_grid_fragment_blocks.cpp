#include "element_grid_block_breaks_internal.hpp"
#include "element_grid_fragment_sources_internal.hpp"
#include "element_grid_wrapper_breaks_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {

// Break §4.1 class A: only boundaries between in-flow siblings. A
// wrapper spans its children's runs, so its edge requests meet theirs
// on the same line. Do not infer a break between parent and child.
struct BlockRuns {
  GridLayout layout;
  float top;
  const WrapperBreaks* wrappers;
  bool lines = true;

  void append(const StyledElement& block) {
    auto& rows = layout.rows;
    bool first = true;
    for (const auto& child : block.children()) {
      if (!child || child->position() != Position::relative) continue;
      const auto bounds = child->layout_bounds();
      auto& height = layout.content.size.height;
      if (bounds) height = std::max(height, bounds->origin.y - top + bounds->size.height);
      if (!first) {
        const float edge = bounds ? bounds->origin.y - top : -1;
        rows.sizes.push_back(edge - rows.offsets.back());
        rows.offsets.push_back(edge);
      }
      first = false;
      // Each atomic child of this native vertical stack is one
      // already-laid-out line, not a block-level break request.
      if (child->flex_item().inline_block) continue;
      lines = false;
      const auto& rules = child->grid_placement().breaks;
      const auto index = layout.item_breaks.size();
      const int start = static_cast<int>(rows.sizes.size());
      layout.item_breaks.push_back({start, start + 1, 0, 1, rules, GridBreakAxis::rows});
      if (const auto* nested = break_stack(*child)) {
        append(*nested);
        layout.item_breaks[index].row_end = static_cast<int>(rows.sizes.size()) + 1;
      } else if (wrappers) {
        wrappers->append(layout, *child, layout.item_breaks[index], true, true);
      }
    }
  }
};

} // namespace

// Reuse the nested clip and page-side machinery, not Grid track sizing.
// Keep natural opportunities as well as forced ones. A stack with
// non-monotone boundaries cannot be clipped as successive source runs.
void capture_block_flow(FragmentSources& sources, const Element& element, const WrapperBreaks* wrappers,
                        bool reversed) {
  const auto* block = break_stack(element);
  const auto bounds = element.layout_bounds();
  if (!block || !bounds) return;
  BlockRuns runs{{}, bounds->origin.y, wrappers};
  auto& layout = runs.layout;
  auto& rows = layout.rows;
  layout.content.size = bounds->size;
  layout.container_breaks = element.grid_placement().breaks;
  layout.container_breaks.inherit_lines(sources.layout.container_breaks);
  rows.offsets.push_back(0);
  runs.append(*block);
  if (rows.sizes.empty() && layout.content.size.height == bounds->size.height) return;
  rows.sizes.push_back(layout.content.size.height - rows.offsets.back());
  const auto points = layout.break_points(sources.host);
  const bool forced = std::find(points.begin()+1, points.end()-1, GridBreak::force) != points.end()-1;
  // Opposite progressions keep graphical slicing. Do not hide a
  // forced cut: the caller must reject unsupported internal geometry.
  if (!forced && (reversed || std::ranges::any_of(rows.sizes, [](float size) { return !(size >= 0); }))) return;
  layout.row_breaks = layout.break_points(GridFragmentainer::page);
  auto& leaf = sources.nested[&element];
  leaf.forced_stack = forced;
  leaf.line_boxes = runs.lines;
  leaf.offsets.assign(rows.offsets.begin(), rows.offsets.end());
  leaf.layout = std::move(layout);
}

} // namespace cgpui::grid_detail
