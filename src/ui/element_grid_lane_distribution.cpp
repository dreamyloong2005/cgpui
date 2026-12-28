#include "element_grid_lane_distribution_internal.hpp"

namespace cgpui::grid_detail {

// Grid 3 §6: the track traversal direction, not the stacking
// direction, defines flow-start and flow-end along the grid axis.
GridDistribution track_distribution(GridDistribution alignment, bool reverse) {
  using D = GridDistribution;
  switch (alignment) {
    case D::flow_start: return reverse ? D::end : D::start;
    case D::flow_end: return reverse ? D::start : D::end;
    case D::safe_flow_start: return reverse ? D::safe_end : D::start;
    case D::safe_flow_end: return reverse ? D::start : D::safe_end;
    default: return alignment;
  }
}

// §6.3: there is only one alignment subject in the stacking axis. The
// distributed keywords use their fallback; normal/stretch follow the flow.
float stacking_origin(GridDistribution alignment, float room, bool reverse) {
  using D = GridDistribution;
  // CSS Align 3 §4.4: safe overflow falls back to flow-start, not
  // logical start. In fill-reverse the overflowing range ends at the far edge.
  const float flow_start = reverse ? room : 0;
  switch (alignment) {
    case D::end: return room;
    case D::stretch:
    case D::space_between: // CSS Align 3 §4.3: safe flow-start for one subject.
    case D::flow_start:
    case D::safe_flow_start: return flow_start;
    case D::flow_end: return reverse ? 0 : room;
    case D::safe_flow_end: return room < 0 ? flow_start : room - flow_start;
    case D::baseline: case D::safe_start: return room < 0 ? flow_start : 0;
    case D::last_baseline:
    case D::safe_end: return room < 0 ? flow_start : room;
    case D::center: return room / 2;
    case D::space_evenly:
    case D::space_around:
    case D::safe_center: return room < 0 ? flow_start : room / 2;
    default: return 0;
  }
}

} // namespace cgpui::grid_detail
