#pragma once

#include "element_grid_model_internal.hpp"

#include <utility>

namespace cgpui::grid_detail {

// The local inline axis can correspond to its parent's block axis, and
// either axis can be reversed. All ranges remain in logical track order.
struct SharedAxis {
  const Axis& tracks;
  const AxisSpec& spec;
  Range range;
  int before;
  bool reverse;
};

[[nodiscard]] SharedAxis shared_axis(const ParentTracks& parent, bool columns);
void constrain_shared_axes(const ParentTracks& parent, LayoutConstraints& limits, Size area);
[[nodiscard]] std::pair<float, float> edge_insets(const Style& box, bool width,
                                                  bool reversed);
void subgrid_box(Style& box, LayoutInput& input);
void inherit_axis(AxisSpec& axis, const ParentTracks& parent, bool columns,
                  const Style& box, bool custom_gap);
void inherit_names(AxisSpec& axis, const SharedAxis& from, const GridLineNames& names,
                   std::span<const GridRepeat> repeats);
[[nodiscard]] std::size_t fixed_line_count(const GridLineNames& names, std::span<const GridRepeat> groups);
void append_subgrid_names(GridLineNames& lines, const GridLineNames& names,
                          std::span<const GridRepeat> groups);
void register_area(Spec& spec, GridArea area);
void inherit_areas(Spec& spec, const ParentTracks& parent);
[[nodiscard]] std::pair<Range, Range> resolve_item(const Element& child, const Spec& spec);
[[nodiscard]] int line_span(const GridLineNames& names, std::span<const GridRepeat> groups);
struct Contribution;
struct ProjectionBudget {
  std::size_t candidates = 0, visits = 0;
  bool exceeded = false;
};
void group_automatic_lanes(std::vector<Contribution>& items);
void project_automatic_lanes(ProjectionBudget* budget, std::vector<Contribution>& source,
                             std::vector<Contribution>& out,
                             int count, float start, float end, float gutter);
void project_items(std::vector<Contribution>& items, std::size_t first,
                   const SharedAxis& from, float start, float end, float gutter);
void merge_projected(Contribution& largest, const Contribution& item);
void finish_projection(std::span<Contribution> items);

} // namespace cgpui::grid_detail
