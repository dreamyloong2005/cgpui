#pragma once

#include "element_grid_lanes_internal.hpp"

#include <map>
#include <tuple>

namespace cgpui::grid_detail {

// §3.4.2: virtual items include their shared baseline and the largest
// shimmed contribution in each group. Keep automatic minima distinct.
class LaneBaselines {
 public:
  bool add(const GridLaneItem& item, Range range, LaneParent parent);
  bool project(std::vector<Contribution>& measures, std::span<const int> collapsed,
               std::size_t& visits) const;

 private:
  using Key = std::tuple<int, int, bool, bool>; // start, span, last, automatic
  std::map<Key, Contribution> groups_;
};

bool position_lane_baselines(GridLaneLayout& result, std::span<const GridLaneItem> items,
                             LaneParent parent);

[[nodiscard]] bool shared_lane_axis(const GridElement* child, bool width);
using LaneParentFor = std::function<ParentTracks(std::size_t, Range)>;
bool lane_baseline_items(const Layout& layout, const Plan& plan, LayoutInput input,
                         const GridLaneLayout& result, bool width, const LaneParentFor& parent_for,
                         std::span<int> measured_at, std::vector<Contribution>& out);

} // namespace cgpui::grid_detail
