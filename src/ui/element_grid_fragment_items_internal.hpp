#pragma once
#include "cgpui/ui/grid_fragment_flow.hpp"
#include "element_grid_fragment_sources_internal.hpp"
#include <limits>
namespace cgpui::grid_detail {
struct FragmentWriter {
  GridFragmentFlow& flow;
  std::vector<std::size_t> path;
  double overflow = 0;
  float shift = 0;
  bool external_unfragmented = false, root_started = false;
};
struct FragmentAxis {
  bool width, reversed;
  float page;
  GridFragmentainer host;
  GridPageSequence sequence;
  // A page edge belongs to the preceding fragment until a cut consumes it.
  double fragment_start = 0;
  double stop = std::numeric_limits<double>::infinity();
  float extent(Rect box) const;
  float start(Rect box, Rect area) const;
  double advance(double position, float length) const;
  Result<double> slice(const FragmentItem&, double, FragmentWriter&, const struct FragmentProjection* = nullptr) const;
  Result<double> paginate(const GridElement&, const FragmentSources&, const GridLayout&,
                          double, FragmentWriter&, std::span<const std::size_t> earliest = {}) const;
  Result<double> paginate_tracks(const GridElement&, const FragmentSources&, const GridLayout&,
      double, FragmentWriter&, std::span<const std::size_t>, struct FragmentViewport&) const;
};

using FragmentTracks = std::vector<std::vector<FragmentItem>>;
bool empty_first_fragment(const FragmentItem&, GridFragmentainer);
Result<FragmentTracks> collect_fragment_items(const GridElement&, const FragmentSources&);
} // namespace cgpui::grid_detail
