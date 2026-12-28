#pragma once

#include "element_grid_fragment_items_internal.hpp"

namespace cgpui::grid_detail {

Rect fragment_interval(const FragmentAxis&, Rect, float start, float length);

// Absolute destinations for tracks already paginated in this container.
// Store only actual page cuts; an unbroken span need not walk its tracks.
struct FragmentSpans {
  const GridUsedTracks& tracks;
  const std::vector<GridBreak>& points;
  double first_fragment = 0;
  std::vector<double> starts;
  std::vector<std::size_t> cuts;
  std::vector<std::size_t> blank_before;
  std::vector<bool> monoliths;

  void prepare_columns(const FragmentAxis&, const GridElement&, const FragmentTracks&);
  bool overflows_column() const;
  Result<double> slice(const FragmentAxis&, const FragmentItem&, float delta, bool stretch,
                       double& position, FragmentWriter&) const;
  Result<double> nested(const FragmentAxis&, const FragmentItem&, float origin, double position,
                        std::span<const std::size_t> remaining, FragmentWriter&) const;
};

} // namespace cgpui::grid_detail
