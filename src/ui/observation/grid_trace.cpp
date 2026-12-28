#include "grid_trace_internal.hpp"

#include "../element_grid_internal.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <utility>

namespace cgpui::detail {
namespace {
using grid_detail::AxisView;

bool fits(AxisView view, std::size_t& tracks, std::size_t& bytes) {
  const auto& a = view.axis;
  if (a.stacking) return true;
  if (a.sizes.size() > tracks) return false;
  tracks -= a.sizes.size();
  for (const auto& line : a.names) {
    for (const auto& name : line) {
      // Charge a terminator too, so empty names cannot bypass the limit.
      if (name.size() >= bytes) return false;
      bytes -= name.size() + 1;
    }
  }
  return true;
}

GridAxisSample copy_axis(AxisView view, Rect content) {
  const auto& a = view.axis;
  GridAxisSample out{view.horizontal, view.reversed, a.inherited, a.stacking, a.gap};
  if (a.stacking) return out;
  out.explicit_start = view.before;
  out.explicit_count = view.count;
  out.names = a.names;
  out.tracks.reserve(a.sizes.size());
  for (std::size_t i = 0; i < a.sizes.size(); ++i) {
    auto bounds = content;
    auto& origin = view.horizontal ? bounds.origin.x : bounds.origin.y;
    auto& extent = view.horizontal ? bounds.size.width : bounds.size.height;
    const auto offset = static_cast<float>(a.offsets[i]);
    origin += view.reversed ? extent - offset - a.sizes[i] : offset;
    extent = a.sizes[i];
    const auto separation = i + 1 == a.sizes.size() ? 0.0F :
        static_cast<float>(a.offsets[i + 1] - a.offsets[i] - a.sizes[i]);
    out.tracks.push_back({bounds, separation, a.sizing[i].collapsed});
  }
  return out;
}
} // namespace

GridTrace::GridTrace(const ObservationLimits& limits)
    : max_nodes_(limits.max_nodes), tracks_left_(limits.max_grid_tracks),
      bytes_left_(limits.max_string_bytes) {}

void GridTrace::discard(const Element* owner) {
  if (auto old = pending_.find(owner); old != pending_.end()) {
    const auto& grid = old->second.sample;
    tracks_left_ += grid.columns.tracks.size() + grid.rows.tracks.size();
    bytes_left_ += old->second.bytes;
    pending_.erase(old);
  }
}

void GridTrace::record(const Element& owner, Rect content, AxisView columns, AxisView rows) {
  // Also replace an unindexed owner when the placement index reached its cap.
  discard(&owner);
  auto tracks = tracks_left_, bytes = bytes_left_;
  if (pending_.size() >= max_nodes_ || !fits(columns, tracks, bytes) || !fits(rows, tracks, bytes)) return;
  pending_.emplace(&owner, Entry{{0, content, copy_axis(columns, content), copy_axis(rows, content)},
                                 bytes_left_ - bytes});
  tracks_left_ = tracks;
  bytes_left_ = bytes;
}

void GridTrace::bind(const Element& owner, FrameSample& frame, std::size_t node) {
  if (!dynamic_cast<const GridElement*>(&owner)) return;
  const auto it = pending_.find(&owner);
  if (it == pending_.end() || !frame.nodes[node].bounds) {
    frame.grid_samples_incomplete = true;
    return;
  }
  // Parent placement, animation and scrolling may have translated the box
  // after the child's layout returned. Use the same origin as the node tree.
  const auto origin = frame.nodes[node].bounds->origin;
  const auto translate = [origin](Rect& r) {
    r.origin.x += origin.x;
    r.origin.y += origin.y;
  };
  auto& grid = it->second.sample;
  grid.node = node;
  translate(grid.content);
  for (auto* axis : {&grid.columns, &grid.rows})
    for (auto& track : axis->tracks) translate(track.bounds);
  bound_bytes_ += it->second.bytes;
  frame.grids.push_back(std::move(grid));
  pending_.erase(it);
}

void GridTrace::finish(FrameSample& frame, std::size_t remaining_bytes) {
  pending_.clear();
  // Node strings have priority. The optional trace cannot fail the frame.
  if (bound_bytes_ > remaining_bytes) {
    frame.grids.clear();
    frame.grid_samples_incomplete = true;
  }
}
} // namespace cgpui::detail
