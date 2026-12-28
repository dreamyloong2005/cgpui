#pragma once

#include "element_flex_block_internal.hpp"

namespace cgpui::flex_detail {

// CSS 2 §8.3.1: a collapsing set keeps both extrema, not the
// intermediate sum, even through an empty in-flow block.
struct AdjoiningMargins {
  float positive = 0, negative = 0;
  [[nodiscard]] float adjustment(float margin);
};

// A plain block's measurement and placement use identical exclusion geometry.
struct BlockFlow {
  bool vertical, nowrap, rtl;
  float available;
  bool from_right;
  float cursor = 0, run = 0, line = 0, widest = 0, minimum = 0;
  AdjoiningMargins adjoining;
  float bottom = 0;
  struct Float { float edge, end; bool right; };
  struct Gap { float left = 0, right = 0, next = indefinite; };
  std::vector<Float> floats;

  Point add(Box&, const Element&, Size basis, LayoutInput);
  [[nodiscard]] float join_margins(const Box&, const Element&);
  void finish();
  void close_line();
  Gap gap(float y) const;
  Point float_box(Size size, bool right);
  float avoid_floats(Box&, const Element&, Size basis, LayoutInput);
};

[[nodiscard]] bool floating(const FlexItem& item);
[[nodiscard]] Size outer(const Box& box);

} // namespace cgpui::flex_detail
