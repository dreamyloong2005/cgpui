#include "element_grid_ratio_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

// The height pass already transferred a definite height and measured the
// min-content floor at this column width. Repeating that probe would erase
// descendant positions and force a second recursive layout at every level.
bool measured_transfer(const Item& item, const GridElement* grid, Size area) {
  const auto& p = item.element->grid_placement();
  if (!grid || !item.reusable_height || !p.aspect_ratio || needs_item_keywords(p) ||
      SubjectStyle(*item.element).content_baseline != GridContentBaseline::none || !transfers_width(p, grid->style()) ||
      grid->grid_template().shares_axis(true) || grid->grid_template().shares_axis(false) ||
      (p.limits.min_height && p.limits.min_height->has_percentage()) ||
      (p.limits.max_height && p.limits.max_height->has_percentage())) return false;
  const auto& m = grid->style().margin;
  return !m.top && !m.bottom && !m.left && !m.right &&
         item.measured.width == area.width && item.measured.height == area.height;
}

// A parent Grid resolves its items' ratios against their areas, including
// stretch and intrinsic probes. Do not transfer those dimensions a second time.
bool standalone_ratio(const GridElement& root, const LayoutInput& input) {
  const auto& ratio = root.grid_placement().aspect_ratio;
  return !input.parent_tracks && root.grid_template().automatic_minimum && ratio &&
         ratio->width > 0 && ratio->height > 0 &&
         std::isfinite(ratio->width) && std::isfinite(ratio->height);
}

void resolve_container_ratio(const GridElement& root, LayoutInput& input, Style& box) {
  if (!standalone_ratio(root, input)) return;
  const auto ratio = *root.grid_placement().aspect_ratio;
  auto& limits = input.constraints;
  auto& lo = limits.min_size;
  auto& hi = limits.max_size;
  const bool x = box.preferred_size.width > 0 || lo.width == hi.width;
  const bool y = box.preferred_size.height > 0 || lo.height == hi.height;
  if (x && y) return;
  const auto& t = root.grid_template();
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  if (x || y) {
    // Resolve a definite preferred size with its own constraints first.
    // transfer_ratio removes the margin and padding (including CSS borders).
    const auto outer = resolve_stack_box({}, box, limits).outer;
    if (x) lo.width = hi.width = outer.width;
    else lo.height = hi.height = outer.height;
    if (y == horizontal && t.inline_sizing != GridSizing::automatic &&
        t.inline_sizing != GridSizing::inline_grid) return;
    transfer_ratio(limits, box, box.padding, ratio, {x, y});
    return;
  }
  // CSS Sizing 4 §4.4 / Grid §7.2.3.2. The block-axis minimum and
  // maximum constrain intrinsic inline sizing *before* repeat counting.
  // A minimum is not a definite preferred size: repetition rounds up.
  const auto& p = box.padding;
  const auto& m = box.margin;
  const float dx = p.left + p.right + m.left + m.right;
  const float dy = p.top + p.bottom + m.top + m.bottom;
  const auto transfer = [&](Size s) {
    return horizontal ? std::max(0.0F, s.height - dy) * ratio.width / ratio.height + dx
                      : std::max(0.0F, s.width - dx) * ratio.height / ratio.width + dy;
  };
  auto& min = horizontal ? box.min_size.width : box.min_size.height;
  auto& max = horizontal ? box.max_size.width : box.max_size.height;
  min = std::max(min, std::min(transfer(box.min_size), max));
  max = std::max(min, std::min(max, transfer(box.max_size)));
}

} // namespace cgpui::grid_detail
