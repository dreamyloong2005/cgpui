#pragma once

#include "element_grid_model_internal.hpp"

namespace cgpui::grid_detail {

// Grid 2 §12.1: can the assigned row size affect the item's width
// through line wrapping or a descendant's size transfer?
[[nodiscard]] bool relays_height(const GridTemplate& parent, const Element& item, DpiScale scale);

// A shared column can contain independent non-fixed rows even when
// the corresponding parent row is fixed.
[[nodiscard]] bool projects_inline(const Element&, bool width);

void restart_columns(Axis& columns, const AxisSpec& spec, const Plan& plan);

struct Contribution;
void shared_ratio_minimum(const GridTemplate&, const Element&, Contribution&);

} // namespace cgpui::grid_detail
