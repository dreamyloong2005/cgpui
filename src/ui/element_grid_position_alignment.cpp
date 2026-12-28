#include "element_grid_position_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <limits>

namespace cgpui::grid_detail {

// Align §§4.2, 6.1.2: an absolute subject cannot share a baseline.
GridAlign positioned_fallback(GridAlign value) {
  if (value == GridAlign::baseline) return GridAlign::safe_self_start;
  if (value == GridAlign::last_baseline) return GridAlign::safe_self_end;
  return value;
}

PositionInsets positioned_insets(const Element& element, Size area) {
  const auto& p = element.grid_placement();
  auto used = element.inset();
  resolve_edges(used, p.inset, area, true);
  // Authored zero wins against the opposite offset, unlike auto.
  const auto& f = p.explicit_insets;
  return {used, {f.left || p.inset.left || used.left, f.right || p.inset.right || used.right,
                 f.top || p.inset.top || used.top, f.bottom || p.inset.bottom || used.bottom}};
}

// Align §4.4.1.2: extend toward reachable overflow in the original CB's
// direction, which may differ from the forwarded static parent's.
void extend_scroll_limit(Edges& limit, bool reverse) {
  constexpr float infinity = std::numeric_limits<float>::infinity();
  if (reverse) limit.start = -infinity;
  else limit.end = infinity;
}

float PositionedAxis::position(GridAlign align, float origin, float available,
                               float size, Edges limit, bool unsafe) const {
  using A = GridAlign;
  // Position §3.5.1: collapse an inverted inset rectangle at its stronger edge.
  if (low_set && high_set && available < 0) {
    if (reverse) origin += available;
    available = 0;
  }
  const float room = available - size;
  if (low_set != high_set) return low_set ? origin : origin + room;
  // Position §4.2: distribute negative space too, except paired inline margins.
  if (low_set && (auto_low || auto_high)) {
    if (!auto_low || !auto_high) return origin + (auto_low ? room : 0.0F);
    if (inline_axis && room < 0) return origin + (reverse ? room : 0.0F);
    return origin + room / 2;
  }
  // Position §5: both insets specified and no auto margin. Default
  // alignment gets overflow protection too, except for normal.
  const bool protect = low_set && !unsafe && align != A::automatic && align != A::normal;
  const bool safe = protect || align == A::safe_start || align == A::safe_end || align == A::safe_center;
  const float delta = align == A::safe_end ? room :
      align == A::safe_center ? room / 2 : offset(align, room, {});
  const float wanted = origin + (reverse ? room - delta : delta);
  if (!safe || room >= 0) return wanted;

  // Box Alignment §4.4.1.2: cover the smaller alignment rectangle.
  limit.start = std::min(limit.start, origin);
  limit.end = std::max(limit.end, origin + available);
  if (size > limit.end - limit.start) return reverse ? limit.end - size : limit.start;
  return std::clamp(wanted, limit.start, limit.end - size);
}

} // namespace cgpui::grid_detail
