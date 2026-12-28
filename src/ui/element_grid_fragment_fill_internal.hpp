#pragma once

#include "element_grid_fragment_items_internal.hpp"

namespace cgpui::grid_detail {

float box_limit(const StyledElement&, bool width, float basis, float used);
void include_start_margin(const FragmentAxis&, const Element&, const FragmentItem&, GridItemSlice&);

struct FragmentFills {
  const FragmentAxis& axis;
  FragmentWriter& writer;
  struct Block {
    std::size_t first, last;
    float shift;
    double stop;
    bool stretch, internal;
  };
  std::vector<Block> blocks;

  void record(const Element&, const FragmentItem&, std::size_t first, double start, double end,
              bool stretch, bool rigid);
  Result<double> finish(double end, double continuous_end) const;
};

} // namespace cgpui::grid_detail
