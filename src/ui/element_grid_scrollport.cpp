#include "cgpui/ui/grid_scrollport.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "element_grid_lane_overflow_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace {

bool reserve(float& lower, float& upper, float preferred, float padding, float gutter) {
  if (!std::isfinite(lower) || lower < 0 || !(upper >= lower)) return false;
  // A classic scrollbar sits inside a definite padding box; with an
  // intrinsic size it is added to the box instead of shrinking the child.
  if (preferred > 0) lower = upper = std::clamp(preferred + padding, lower, upper);
  if (upper < gutter + padding) return false;
  lower = std::max(0.F, lower - gutter);
  upper -= gutter;
  return true;
}

bool valid(GridOverflow value) {
  return value == GridOverflow::automatic || value == GridOverflow::scroll || value == GridOverflow::hidden;
}

float clamp_offset(float requested, float limit, bool reversed) {
  limit = std::max(0.F, limit);
  return reversed ? std::clamp(requested, -limit, 0.F) : std::clamp(requested, 0.F, limit);
}

} // namespace

Result<GridScrollport> layout_grid_scrollport(
    const GridElement& root, GridScrollbarOptions options, LayoutInput input) {
  const auto invalid = [](const char* reason) {
    return std::unexpected(Error{ErrorCode::invalid_argument, reason});
  };
  const auto& t = root.grid_template();
  const auto& s = root.style();
  if (input.parent_tracks || !valid(options.x) || !valid(options.y) ||
      s.percentage_size.width || s.percentage_size.height ||
      s.min_size.width || s.min_size.height || s.max_size.width != Style{}.max_size.width ||
      s.max_size.height != Style{}.max_size.height || t.shares_axis(true) || t.shares_axis(false))
    return invalid("expected a standalone Grid with resolved dimensions");
  for (const auto& e : {s.margin, s.border_width})
    if (e.left || e.right || e.top || e.bottom)
      return invalid("external margins and borders belong to the scroll frame");
  const auto& p = s.padding;
  const auto size = s.preferred_size;
  for (float v : {size.width, size.height, p.left, p.right, p.top, p.bottom,
                  options.gutters.width, options.gutters.height})
    if (v < 0 || !std::isfinite(v)) return invalid("invalid Grid scrollport dimension");

  if (!std::isfinite(options.offset.x) || !std::isfinite(options.offset.y))
    return invalid("nonfinite Grid scroll offset");
  GridScrollport result;
  result.horizontal = options.x == GridOverflow::scroll;
  result.vertical = options.y == GridOverflow::scroll;
  for (;;) {
    const float dx = result.vertical ? options.gutters.width : 0;
    const float dy = result.horizontal ? options.gutters.height : 0;
    auto probe = input;
    auto& [lo, hi] = probe.constraints;
    if (!reserve(lo.width, hi.width, size.width, p.left + p.right, dx) ||
        !reserve(lo.height, hi.height, size.height, p.top + p.bottom, dy))
      return invalid("invalid or insufficient Grid scrollbar space");
    result.layout = root.layout_grid(probe, GridLayoutHost::scrollport);
    const auto client = result.layout.box.size;
    const auto scroll = result.layout.scroll_size;
    if (!std::isfinite(client.width + dx) || !std::isfinite(client.height + dy) ||
        !std::isfinite(scroll.width) || !std::isfinite(scroll.height))
      return invalid("nonfinite Grid scrollport");
    // Reflow after each new reservation, since a second scrollbar may
    // become necessary. Start afresh on each layout, never with stale bars.
    const bool x = options.x == GridOverflow::automatic && scroll.width > client.width;
    const bool y = options.y == GridOverflow::automatic && scroll.height > client.height;
    if ((!x || result.horizontal) && (!y || result.vertical)) {
      result.frame = {client.width + dx, client.height + dy};
      const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
      const auto [rx, ry] = grid_detail::scroll_origin(t);
      result.client = {{horizontal && t.used_rtl() ? dx : 0, 0}, client};
      result.origin = {rx ? scroll.width - client.width : 0, ry ? scroll.height - client.height : 0};
      result.offset = {clamp_offset(options.offset.x, scroll.width - client.width, rx),
                       clamp_offset(options.offset.y, scroll.height - client.height, ry)};
      return result;
    }
    result.horizontal |= x;
    result.vertical |= y;
  }
}

} // namespace cgpui
