#pragma once

#include "cgpui/ui/flex_fragment_flow.hpp"

namespace cgpui {
class PaintList;

namespace flex_detail {

// A source slice is in unchanged layout coordinates; the target clip
// spans the sheet in the inline direction, not the container's width.
struct FragmentPage {
  Rect area;
  bool horizontal, reverse;
  bool local = false; // Parent translation already preserves the child's inline position.
  float length(Rect rect) const;
  Rect slice(Rect box, float offset, float size) const;
  void push(PaintList& list, Rect source) const;
  void pop(PaintList& list) const;
  FragmentPage inside(Rect source, float inset) const;
};

void paint_parallel(const FlexElement&, PaintList&, const FragmentPage&,
                    const FlexFragmentFlow&, std::size_t page);

} // namespace flex_detail
} // namespace cgpui
