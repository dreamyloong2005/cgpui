#include "element_grid_baseline_limits_internal.hpp"
#include "element_grid_baseline_gaps_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {

// Grid §§11.3–4: inspect the authored functions. Cyclic percentages
// can look fixed after Axis::fit, but an intrinsic cycle cannot disappear.
bool independent(const Axis& axis, Range range) {
  using Kind = GridTrack::Kind;
  const auto fixed = [&](Kind k) {
    return k == Kind::pixels || (k == Kind::percentage && axis.definite);
  };
  for (int i = range.start; i < range.end(); ++i) {
    if (axis.sizing[i].collapsed) continue;
    const auto& t = axis.tracks[i];
    const auto min = t.kind == Kind::minmax ? t.minimum : t.kind;
    const auto max = t.kind == Kind::minmax ? t.maximum : t.kind;
    if (!fixed(min) || !(fixed(max) || (axis.definite && max == Kind::fraction))) return false;
  }
  return true;
}

} // namespace

bool percentage_baseline_limits(const GridPlacement& p, bool width) {
  const auto& min = width ? p.limits.min_width : p.limits.min_height;
  const auto& max = width ? p.limits.max_width : p.limits.max_height;
  return (min && min->has_percentage()) || (max && max->has_percentage());
}

bool needs_baseline_limit_probe(const Contribution& c, const Axis& axis, bool width) {
  if (!c.participant || !c.baseline_inset) return false;
  const auto& p = c.participant->grid_placement();
  if (!percentage_baseline_limits(p, width)) return false;
  const auto* style = box_style(unwrap(c.participant));
  return !(style && percentage_item_size(p, *style, width)) && !independent(axis, c.range);
}

std::optional<float> resolve_baseline_extent(const Contribution& c, const Axis& axis,
                                             bool width, GridWritingMode mode) {
  const auto& item = *c.participant;
  const auto& p = item.grid_placement();
  const auto* style = box_style(unwrap(&item));
  const bool intrinsic = !independent(axis, c.range);
  if (intrinsic && style && percentage_item_size(p, *style, width)) return {};

  // Resolve percentages against the local area, not a max-size. For
  // an auto size the upper bound alone is not the actual box extent.
  const float inset = *c.baseline_inset;
  // The unshimmed intrinsic probe also needs the used gap to decide
  // whether the clamp is active. Keep its change out of track sizing.
  float used_inset = inset;
  if (intrinsic && c.baseline_gaps) {
    auto projected = c;
    resolve_baseline_gaps(projected, axis);
    used_inset = *projected.baseline_inset;
  }
  const float room = positive(axis.length(c.range) - used_inset);
  const bool in = width == (SubjectStyle(item).writing_mode.value_or(mode) == GridWritingMode::horizontal_tb);
  const float large = positive(c.max_content - inset);
  const float measured = in ? std::clamp(room, positive(c.min_content - inset), large) : large;
  LayoutConstraints limits;
  Size basis = limits.max_size;
  (width ? basis.width : basis.height) = room;
  constrain_css_item(limits, item, basis);
  const float extent = std::clamp(measured, width ? limits.min_size.width : limits.min_size.height,
                                  width ? limits.max_size.width : limits.max_size.height);
  // An inactive percentage min/max leaves the item's size independent.
  if (intrinsic && measured != extent) return {};
  return extent;
}

} // namespace cgpui::grid_detail
