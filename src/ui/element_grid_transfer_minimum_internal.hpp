#pragma once

#include "element_grid_model_internal.hpp"

namespace cgpui::grid_detail {
struct Contribution;

[[nodiscard]] std::optional<float> fixed_track_maximum(const Axis&, const AxisSpec&, int index);
[[nodiscard]] float fixed_track_gap(const AxisSpec&);

// Resolve the ordinary minimum and the cross-track bound on a
// transferred size suggestion, keeping intrinsic sizes independent.
void cap_transfer_minimum(Contribution& item, const Element& element, bool width,
                          Size fit_max, const ParentTracks& parent);

} // namespace cgpui::grid_detail
