#pragma once

#include "cgpui/core/geometry.hpp"

namespace cgpui {
class StyledElement;
struct Style;

namespace flex_detail {

// CSS placement retains a border box. Ordinary widget layout restores
// the widget's original overflow contract.
struct BlockClip {
  static void placed(const StyledElement& block);
  static Size client(const Style& style, Size border, Size gutters);
  static Rect descendants(const Style& style, Rect border, Size gutters);
};

} // namespace flex_detail
} // namespace cgpui
