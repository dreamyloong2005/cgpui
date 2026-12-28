#pragma once

#include "element_grid_wrapper_breaks_internal.hpp"

namespace cgpui::grid_detail {
void capture_breaks(GridLayout& result, const Item& item, const WrapperBreaks* wrappers = nullptr);
void contain_breaks(GridLayout& result, const GridContainment& containment);

// Active only for the final in-flow layout, never for measurement probes.
class BreakCapture {
 public:
  BreakCapture(GridLayout* outer, ParentTracks& binding, struct FragmentSources* flow);
  void propagate() const;
  void record(const Item& item, Size size, Point inset, Point shift) const;

 private:
  GridLayout* outer_;
  const ParentTracks& binding_;
  std::unique_ptr<GridLayout> standalone_;
  std::unique_ptr<WrapperBreaks> wrappers_;
  FragmentSources* flow_;
};

} // namespace cgpui::grid_detail
