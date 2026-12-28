#include "element_grid_cross_basis_internal.hpp"
#include "element_grid_feedback_internal.hpp"
#include "element_grid_limits_internal.hpp"
#include "element_grid_ratio_internal.hpp"

#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>

namespace cgpui {

std::optional<float> GridIntrinsicMeasurement::grid_min_content_height(DpiScale) const {
  return {};
}

namespace grid_detail {

std::optional<float> vertical_minimum(const Element& item, DpiScale scale) {
  auto* custom = dynamic_cast<const GridIntrinsicMeasurement*>(unwrap(&item));
  return custom ? custom->grid_min_content_height(scale) : std::nullopt;
}

// A definite height transfers the same width at both passes except
// for shared tracks or cyclic constraints. Avoid recursive reprobes.
static bool independent_ratio(const Element& item) {
  const auto& p = item.grid_placement();
  if (!p.aspect_ratio || (p.limits.min_height && p.limits.min_height->has_percentage()) ||
      (p.limits.max_height && p.limits.max_height->has_percentage())) return false;
  const auto* grid = dynamic_cast<const GridElement*>(unwrap(&item));
  if (!grid || !transfers_width(p, grid->style())) return false;
  const auto& t = grid->grid_template();
  return !t.shares_axis(true) && !t.shares_axis(false) &&
         t.writing_mode == GridWritingMode::horizontal_tb;
}

// §12.1: size columns before rows, then make at most one correction
// per axis. An intrinsic query stops before fitting the requested axis:
// fit() would replace its intrinsic growth limits with used values.
void Layout::size_tracks(std::optional<bool> intrinsic_width) {
  const bool first_width = horizontal_ || !t_.automatic_minimum;
  const bool columns_first = first_width == horizontal_;
  Axis& first = columns_first ? columns_ : rows_;
  Axis& second = columns_first ? rows_ : columns_;
  measure(first_width);
  const bool fixed = CrossBasis::final_estimate(second);
  const bool dependent = t_.automatic_minimum && !first.inherited && first.needs_measurement() &&
      std::ranges::any_of(plan_.items, [&](const Item& item) {
    if (projects_inline(*item.element, first_width)) return true;
    if (fixed) return false;
    // An orthogonal horizontal flow can wrap at the fitted physical
    // width. Native widgets need not expose a second intrinsic metric.
    if (!first_width) return true;
    if (independent_ratio(*item.element)) return false;
    if (vertical_minimum(*item.element, input_.scale) || depends_on_ratio(*item.element)) return true;
    return relays_height(t_, *item.element, input_.scale);
  });
  const auto constraints = input_.constraints;
  for (bool feedback : {false, true}) {
    const bool final = feedback || !dependent;
    if (final && intrinsic_width == first_width) return;
    Size natural{};
    (first_width ? natural.width : natural.height) = intrinsic_extent(first);
    const auto content = resolve_stack_box(natural, style_, input_.constraints).content;
    first.fit(first_width ? content.width : content.height);
    measure(!first_width);
    if (final && intrinsic_width) return;
    (first_width ? natural.height : natural.width) = intrinsic_extent(second);
    box_ = resolve_stack_box(natural, style_, input_.constraints);
    second.fit(first_width ? box_.content.height : box_.content.width);
    if (final) return;
    input_.constraints = constraints;
    restart_columns(first, spec_.columns, plan_);
    measure(first_width, true);
    second = Axis(spec_.rows, plan_, false);
  }
}

} // namespace grid_detail
} // namespace cgpui
