#include "element_grid_lane_tracks_internal.hpp"
#include "element_grid_lane_overflow_internal.hpp"
#include "element_grid_content_baseline_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::grid_detail {
namespace {

// Intrinsic contributions precede assignment. Actual stacking sizes are
// obtained later, only once the chosen track breadth is known.
void contribution(GridLaneItem& target, const Element& child, LayoutInput probe,
                  bool width, const Layout& layout, const GridTemplate& grid) {
  Size fit_max{};
  layout.fit_css_item(probe, child, false, false, {}, &fit_max);
  const auto* nested = dynamic_cast<const GridElement*>(unwrap(&child));
  const auto align = alignment(grid, child, grid.writing_mode == GridWritingMode::horizontal_tb);
  float high, low;
  if (width && nested && align != GridAlign::baseline && align != GridAlign::last_baseline &&
      (!probe.animation_state_store || unwrap(&child, false) == nested)) {
    auto style = container_style(*nested, probe);
    high = Layout(*nested, probe, std::move(style)).intrinsic_width(low);
  } else if (!(width && Layout::block_width(child, probe, low, high))) {
    const auto size = child.layout(probe).size;
    high = width ? size.width : size.height;
    low = width ? minimum_width(&child, high, probe.scale)
                : vertical_minimum(child, probe.scale).value_or(high);
  }
  Contribution c{{}, std::clamp(low, 0.F, positive(high)), positive(high)};
  set_css_minimum(c, child, width, fit_max);
  layout.record_baseline(c, child, width);
  if (c.participant) {
    target.baseline = GridLaneBaseline{c.baseline_distance, c.outer_floor};
    // The virtual sizing item contributes the same shim for content
    // and self alignment. The live child keeps its true self alignment:
    // Grid applies the former shim inside the border, not outside.
    const bool cols = width == (grid.writing_mode == GridWritingMode::horizontal_tb);
    auto& p = target.placement;
    if (content_group(grid, child, cols)) {
      const bool last = c.last_baseline != reversed_baseline(grid, p, cols);
      (cols ? p.justify_self : p.align_self) = last ? GridAlign::last_baseline : GridAlign::baseline;
      p.auto_margins = {};
    }
  }
  target.min_content = c.min_content;
  target.max_content = c.max_content;
  target.minimum = c.minimum;
  target.outer_floor = c.outer_floor;
}

} // namespace

std::optional<float> element_lane_tracks(const Layout& layout, const GridTemplate& grid,
    LayoutInput input, Spec& spec, Plan& plan, Axis& axis, GridLaneOptions options,
    std::vector<GridLaneItem>& source, std::vector<LaneItem>& items) {
  const bool cols = options.columns;
  const bool width = cols == spec.horizontal;
  auto& local = cols ? spec.columns : spec.rows;
  const bool probe = !axis.inherited && (local.auto_repeat || axis.needs_measurement());
  std::vector<GridLaneSubgrid> nested;
  input.constraints = {};
  input.parent_tracks = nullptr;
  if (options.stacking_extent)
    (width ? input.constraints.max_size.height : input.constraints.max_size.width) = *options.stacking_extent;
  for (std::size_t i = 0; i < source.size(); ++i) {
    auto& child = *plan.items[i].element;
    auto& entry = source[i];
    entry.placement = lane_placement(child);
    Layout::resolve_item_edges(child, cols ? 0 : options.stacking_extent.value_or(0), true);
    const auto* subgrid = dynamic_cast<const GridElement*>(unwrap(&child));
    if (subgrid) {
      const auto& t = subgrid->grid_template();
      const bool shared = width == (t.writing_mode == GridWritingMode::horizontal_tb);
      if (t.shares_axis(shared)) {
        nested.push_back({i, *subgrid, input});
        auto& p = cols ? entry.placement.column : entry.placement.row;
        if (!p.explicit_span && p.span == 1 && p.span_name.empty())
          p.span = shared ? line_span(t.column_names, t.column_repeats) : line_span(t.row_names, t.row_repeats);
        continue;
      }
    }
    if (probe) contribution(entry, child, input, width, layout, grid);
  }
  if (axis.inherited) {
    if (!local.available) return {};
    for (const auto& entry : source) {
      const auto& p = entry.placement;
      items.push_back({&entry, resolve(cols ? p.column : p.row, local, p.area), items.size()});
    }
    axis.position_inherited();
    return local.available;
  }
  options.intrinsic = !local.available;
  options.available = local.available.value_or(0);
  options.minimum = local.repeat_min;
  options.maximum = local.repeat_max;
  auto measured = measure_lane_tracks(grid, source, options, nested);
  if (!measured) return {};
  for (std::size_t i = 0; i < source.size(); ++i)
    if (source[i].baseline && source[i].placement.content_baseline != GridContentBaseline::none)
      source[i].placement = lane_placement(*plan.items[i].element);
  // The unassigned Grid plan may have created different implicit tracks.
  // Keep its stacking-axis ranges only; use lane indices for all line reads.
  local = std::move(cols ? measured->spec.columns : measured->spec.rows);
  spec.areas = std::move(measured->spec.areas);
  axis = std::move(measured->axis);
  fit_lane_tracks(axis, measured->size, options);
  (cols ? plan.before_columns : plan.before_rows) = measured->before;
  (cols ? plan.columns : plan.rows) = static_cast<int>(axis.sizes.size());
  items = std::move(measured->items);
  for (auto& item : items) item.child = nullptr;
  return measured->size;
}

} // namespace cgpui::grid_detail
