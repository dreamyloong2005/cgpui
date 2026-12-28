#pragma once

#include "cgpui/ui/grid_lane_subgrid.hpp"
#include "element_grid_internal.hpp"
#include <functional>

namespace cgpui::grid_detail {

[[nodiscard]] Result<GridLaneLayout> arrange_lanes(const GridTemplate& grid,
    std::span<const GridLaneItem> source, GridLaneOptions options,
    std::span<const GridLaneSubgrid> children, std::vector<GridLayout>& layouts);
void arrange_lane_children(std::span<const GridLaneSubgrid> children, const GridLaneLayout& layout,
    const Spec& spec, const Axis& tracks, bool columns, int before, std::vector<GridLayout>& out);

struct LaneItem {
  const GridLaneItem* source;
  Range range;
  std::size_t index;
  const GridLaneSubgrid* child = nullptr;
};

struct LaneParent { const Spec& spec; bool columns; const GridTemplate& grid; int before = 0; };
bool valid_lane_item(const GridLaneItem& item);
bool lane_descendants(ProjectionBudget& budget, const GridLaneSubgrid& child, const Axis& axis, LaneParent parent,
                      Range range, std::vector<Contribution>& measures);
bool lane_orientation(const GridTemplate& grid, GridLaneOptions& options);
bool element_lane_options(const GridElement& element, const ParentTracks* parent, GridLaneOptions& options);
[[nodiscard]] Spec unnamed_lane_parent(const Spec&);
void resolve_lane_edges(const GridTemplate& grid, const Element& item, bool columns,
                        bool fill_reverse, float breadth, float stacking_extent);
float lane_gap(const GridTemplate& grid, GridLaneOptions& options, float size);
void align_stacking(GridLaneLayout& result, const GridTemplate& grid,
                    std::span<const GridLaneItem> items, GridLaneOptions options, float gap);

[[nodiscard]] std::optional<std::vector<float>> hypothetical_sizes(
    LaneParent parent, std::span<const GridTrack> list, std::span<const GridRepeat> groups,
    std::span<const LaneItem> items);
[[nodiscard]] bool size_lanes(Axis& axis, std::span<const LaneItem> items, LaneParent parent,
                              bool hypothetical = false);
using LaneMeasure = std::function<void(std::size_t, Range, float)>;
bool stack_lanes(GridLaneLayout&, const Axis&, std::span<const LaneItem>,
                 GridLaneOptions, float gap, const LaneMeasure& measure = {});
} // namespace cgpui::grid_detail
