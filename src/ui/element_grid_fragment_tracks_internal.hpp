#pragma once

#include "element_grid_fragment_items_internal.hpp"
#include <span>

namespace cgpui::grid_detail {

// A continuous grid supplies the source geometry. Only the destination
// cursor advances through pages, including any nested continuations.
struct FragmentTrackPlan {
  const GridUsedTracks& tracks;
  std::span<const double> offsets;
  const std::vector<GridBreak>& points;
  double page, extent;
  bool avoid_edges;
  std::vector<double> prefixes;
  std::vector<bool> vacant;

  struct Start { double position; bool cut; bool fresh = false; };
  [[nodiscard]] bool valid() const;
  void prepare_prefixes(const GridElement&, const FragmentTracks&, const FragmentAxis&);
  [[nodiscard]] Start start(std::size_t index, double cursor, double previous, double stop, bool can_split) const;
  [[nodiscard]] double finish(double cursor, double first) const;
 private:
  void prepare_lines(const FragmentTracks&, const FragmentAxis&);
  [[nodiscard]] double run_size(std::size_t index) const;
};

} // namespace cgpui::grid_detail
