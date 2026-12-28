#include "element_grid_layout_internal.hpp"
#include "element_grid_flow_internal.hpp"

#include <algorithm>
#include <numeric>

namespace cgpui::grid_detail {

// Flow-relative keywords follow the traversal of the alignment axis.
// Ordinary Grid has no traversal reversal.
GridAlign flow_alignment(GridAlign value, bool reverse) {
  using A = GridAlign;
  switch (value) {
    case A::flow_start: return reverse ? A::end : A::start;
    case A::flow_end: return reverse ? A::start : A::end;
    case A::safe_flow_start: return reverse ? A::safe_end : A::safe_start;
    case A::safe_flow_end: return reverse ? A::safe_start : A::safe_end;
    default: return value;
  }
}

GridDistribution logical_distribution(const GridTemplate& t, bool columns) {
  using D = GridDistribution;
  const auto d = columns ? t.justify_content : t.align_content;
  if (!columns || d == D::normal) return d == D::normal ? D::stretch : d;
  const bool left = d == D::left || d == D::safe_left;
  if (!left && d != D::right && d != D::safe_right) return d;
  // justify-content uses line-left/right along the inline axis (§ CSS Align 3).
  const bool safe = d == D::safe_left || d == D::safe_right;
  if (left != t.used_rtl()) return safe ? D::safe_start : D::start;
  return safe ? D::safe_end : D::end;
}

void Axis::position(double available) {
  const float room = static_cast<float>(available - gutter_size() -
      std::accumulate(sizes.begin(), sizes.end(), 0.0));
  const float count = static_cast<float>(
      std::ranges::count(sizing, false, &Sizing::collapsed));
  double cursor = 0;
  float spacing = gap;
  switch (distribution) {
    case GridDistribution::normal:
    case GridDistribution::stretch: {
      const auto n = std::ranges::count(sizing, true, &Sizing::stretch);
      if (n > 0 && room > 0) {
        for (std::size_t i = 0; i < sizes.size(); ++i) {
          if (sizing[i].stretch) sizes[i] += room / n;
        }
      }
      break;
    }
    case GridDistribution::left:
    case GridDistribution::right:
    case GridDistribution::safe_left:
    case GridDistribution::safe_right:
    case GridDistribution::flow_start:
    case GridDistribution::safe_flow_start:
    case GridDistribution::baseline:
    case GridDistribution::safe_start:
    case GridDistribution::start: break;
    case GridDistribution::flow_end:
    case GridDistribution::end: cursor = room; break;
    case GridDistribution::center: cursor = room / 2; break;
    case GridDistribution::safe_center: cursor = std::max(0.0F, room / 2); break;
    case GridDistribution::safe_flow_end:
    case GridDistribution::last_baseline:
    case GridDistribution::safe_end: cursor = std::max(0.0F, room); break;
    case GridDistribution::space_between:
      if (room > 0 && count > 1) spacing += room / (count - 1);
      break;
    case GridDistribution::space_around:
      if (room > 0 && count > 0) {
        spacing += room / count;
        cursor = room / count / 2;
      }
      break;
    case GridDistribution::space_evenly:
      if (room > 0) {
        spacing += room / (count + 1);
        cursor = room / (count + 1);
      }
      break;
  }
  distributed_gap = spacing;
  bool previous = false;
  for (std::size_t i = 0; i < sizes.size(); ++i) {
    if (!sizing[i].collapsed && previous) cursor += spacing;
    offsets[i] = cursor;
    cursor += sizes[i];
    previous = previous || !sizing[i].collapsed;
  }
}

} // namespace cgpui::grid_detail
