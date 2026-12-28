#pragma once

namespace cgpui {

enum class GridContentBaseline { none, first, last };
// If the edge row has no alignment group: the 2025 Grid 1/2 TRs
// synthesize from the edge item, the editor's draft tries natural lines first.
enum class GridBaselineFallback { grid_order, prefer_natural };
enum class GridAlign {
  automatic, normal, stretch, start, end, center, safe_center, safe_end, baseline, last_baseline,
  left, right, safe_left, safe_right, self_start, self_end, safe_self_start, safe_self_end,
  safe_start, flow_start, flow_end, safe_flow_start, safe_flow_end, safe_normal
};

enum class GridDistribution {
  stretch, start, end, center, space_between, space_around, space_evenly,
  safe_center, safe_end, left, right, safe_left, safe_right,
  flow_start, flow_end, safe_flow_start, safe_flow_end, safe_start,
  baseline, last_baseline, normal
};

} // namespace cgpui
