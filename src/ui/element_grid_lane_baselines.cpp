#include "element_grid_lane_baselines_internal.hpp"
#include "element_grid_baseline_group_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {
namespace {

GridAlign alignment(const GridLaneItem& item, LaneParent parent) {
  if (!item.baseline) return GridAlign::normal;
  const auto& p = item.placement;
  const auto& grid = parent.grid;
  const auto& m = p.auto_margins;
  if (parent.columns == parent.spec.horizontal ? m.left || m.right : m.top || m.bottom)
    return GridAlign::normal;
  auto align = parent.columns ? p.justify_self : p.align_self;
  if (align == GridAlign::automatic) align = parent.columns ? grid.justify_items : grid.align_items;
  if ((align == GridAlign::baseline || align == GridAlign::last_baseline) &&
      reversed_baseline(grid, p, parent.columns))
    return align == GridAlign::baseline ? GridAlign::last_baseline : GridAlign::baseline;
  return align;
}

int key(Range range, bool last) {
  return last ? -range.end() : range.start;
}

void shift(Contribution& c, float distance) {
  const float amount = distance - c.baseline_distance;
  c.baseline_distance = distance;
  c.min_content += amount;
  c.max_content += amount;
  c.outer_floor += amount;
  if (c.minimum >= 0) c.minimum += amount;
}

} // namespace

bool LaneBaselines::add(const GridLaneItem& item, Range range, LaneParent parent) {
  const auto align = alignment(item, parent);
  if (align != GridAlign::baseline && align != GridAlign::last_baseline) return false;
  const bool last = align == GridAlign::last_baseline;
  Contribution c{range, item.min_content, item.max_content, item.minimum,
                 false, nullptr, item.baseline->distance, last,
                 std::max(item.outer_floor, item.baseline->outer_floor)};
  const auto [it, inserted] = groups_.try_emplace(Key{range.start, range.span, last, item.minimum < 0}, c);
  if (!inserted) {
    auto& group = it->second;
    shift(group, std::max(group.baseline_distance, c.baseline_distance));
    shift(c, group.baseline_distance);
    group.min_content = std::max(group.min_content, c.min_content);
    group.max_content = std::max(group.max_content, c.max_content);
    group.minimum = std::max(group.minimum, c.minimum);
    group.outer_floor = std::max(group.outer_floor, c.outer_floor);
  }
  return true;
}

bool LaneBaselines::project(std::vector<Contribution>& measures, std::span<const int> collapsed,
                            std::size_t& visits) const {
  const int count = static_cast<int>(collapsed.size()) - 1;
  const auto first = measures.size();
  std::map<int, float> distances;
  for (const auto& [_, item] : groups_) {
    const auto range = item.range;
    const int limit = range.definite() ? range.start : count - range.span;
    for (int start = range.definite() ? range.start : 0; start <= limit; ++start) {
      if (!range.definite() && collapsed[start + range.span] != collapsed[start]) continue;
      visits += range.span;
      if (visits > 16 * 1024 * 1024 || measures.size() >= 1024 * 1024) return false;
      measures.emplace_back(item).range.start = start;
    }
  }
  // Descendants of a subgrid have already been projected into measures.
  // They share lines with the virtual direct items just appended above.
  for (std::size_t i = 0; i < measures.size(); ++i) {
    const auto& item = measures[i];
    if (i < first && !item.participant) continue;
    const int line = key(item.range, item.last_baseline);
    auto [it, inserted] = distances.try_emplace(line, item.baseline_distance);
    if (!inserted) it->second = std::max(it->second, item.baseline_distance);
  }
  // An earlier/later spanner can share this line even if its span
  // differs. Each hypothetical placement has its own shim.
  for (std::size_t i = 0; i < measures.size(); ++i) {
    auto& item = measures[i];
    if (i < first && !item.participant) continue;
    shift(item, distances.at(key(item.range, item.last_baseline)));
    if (!std::isfinite(item.max_content) || !std::isfinite(item.minimum) ||
        !std::isfinite(item.outer_floor)) return false;
  }
  return true;
}

// §6.5: after placement only actual occupants participate in alignment.
// In particular, a large spanner on another track cannot shift this one.
bool position_lane_baselines(GridLaneLayout& result, std::span<const GridLaneItem> items,
                             LaneParent parent) {
  std::map<int, BaselineGroup> distances;
  for (bool apply : {false, true}) {
    for (std::size_t i = 0; i < items.size(); ++i) {
      const auto align = alignment(items[i], parent);
      if (align != GridAlign::baseline && align != GridAlign::last_baseline) continue;
      auto& area = result.areas[i];
      const int line = key({area.track, area.span}, align == GridAlign::last_baseline);
      const float d = items[i].baseline->distance;
      auto& group = distances[line];
      if (!apply) {
        group.include(d);
        if (align == GridAlign::last_baseline) {
          const float extent = std::clamp(area.grid_size, items[i].min_content, items[i].max_content);
          group.constrain_end(d, area.grid_size - extent, false);
        }
      } else if (group.count > 1) {
        area.baseline_shift = group.target() - d;
        if (!std::isfinite(*area.baseline_shift)) return false;
      }
    }
    if (distances.empty()) break;
  }
  return true;
}

} // namespace cgpui::grid_detail
