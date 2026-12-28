#pragma once

#include "../element_grid_observer_internal.hpp"
#include "cgpui/ui/observation/grid.hpp"

#include <unordered_map>

namespace cgpui {
struct FrameSample;
struct ObservationLimits;

namespace detail {

// Pointer identity never escapes the layout/stage pair of one draw.
class GridTrace final : public grid_detail::LayoutObserver {
 public:
  explicit GridTrace(const ObservationLimits& limits);
  void record(const Element&, Rect, grid_detail::AxisView, grid_detail::AxisView) override;
  void bind(const Element&, FrameSample&, std::size_t node);
  void discard(const Element*);
  void finish(FrameSample&, std::size_t remaining_bytes);

 private:
  struct Entry {
    GridSample sample;
    std::size_t bytes;
  };
  std::unordered_map<const Element*, Entry> pending_;
  std::size_t max_nodes_, tracks_left_, bytes_left_, bound_bytes_ = 0;
};

} // namespace detail
} // namespace cgpui
