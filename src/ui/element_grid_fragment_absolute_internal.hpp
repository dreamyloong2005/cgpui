#pragma once

#include "element_grid_fragment_viewport_internal.hpp"

namespace cgpui::grid_detail {

struct PositionedDestination { double at; float length; };
void capture_anchors(const GridElement&, FragmentSources&, const Spec&, const Axis&, int before);
Result<void> fragment_absolute(const FragmentAxis&, const GridElement&, const FragmentSources&,
                               const FragmentViewport&, Rect, double, double, FragmentWriter&);
PositionedDestination positioned_destination(const FragmentAxis&, const GridElement&, const FragmentAnchor&,
                                             const FragmentViewport&, Rect, double, double,
                                             const struct FragmentMarkers&);
Result<void> extend_positioned_fill(const FragmentAxis&, FragmentWriter&, double at, double end);

} // namespace cgpui::grid_detail
