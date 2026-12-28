#pragma once

#include "../element_placement_observer_internal.hpp"

#include <map>
#include <unordered_map>

namespace cgpui::detail {
class FlexTrace;
class GridTrace;

// Each completed CSS placement spans a contiguous interval of observations.
// Remeasuring it invalidates the entire old interval, including descendants
// that will not be visited again. Never walk the application tree here.
class PlacementTrace final : public PlacementObserver {
 public:
  PlacementTrace(std::size_t limit, FlexTrace*, GridTrace*);
  void enter(const Element&) override;
  void leave(const Element&) noexcept override;
  void grid(const Element&) override;

 private:
  struct Range {
    std::size_t first, last;
    bool grid;
  };
  void replace(const Element&, bool grid);
  std::unordered_map<const Element*, Range> ranges_;
  std::map<std::size_t, const Element*> order_;
  std::size_t limit_, serial_ = 0;
  FlexTrace* flexes_;
  GridTrace* grids_;
};
} // namespace cgpui::detail
