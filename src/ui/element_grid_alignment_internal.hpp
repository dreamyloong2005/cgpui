#pragma once

#include "element_grid_subject_internal.hpp"

namespace cgpui::grid_detail {

[[nodiscard]] GridAlign logical_alignment(GridAlign, const GridTemplate&, const SubjectStyle&, bool, bool = false);
[[nodiscard]] GridDistribution logical_distribution(const GridTemplate& t, bool columns);
[[nodiscard]] GridAlign distribution_baseline(const ParentTracks*, const Element&, bool width);
[[nodiscard]] GridAlign alignment(const GridTemplate& t, const Element& e, bool columns);
[[nodiscard]] bool reversed_baseline(const GridTemplate&, const SubjectStyle&, bool columns);
[[nodiscard]] bool stretches(GridAlign align, const Element* element, bool width);
[[nodiscard]] float offset(GridAlign align, float extra, std::optional<float> shift);
void include_flow_box(Size& extent, Rect box, Rect content, EdgeSizes padding, bool rx, bool ry);

} // namespace cgpui::grid_detail
