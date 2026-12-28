#include "element_flex_css_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

float wrapped_extent(std::span<const Item> items, const Context& ctx) {
  const auto lines = break_lines(items, ctx);
  float longest = 0;
  for (const auto& line : lines) {
    float span = 0;
    for (auto i = line.begin; i < line.end; ++i) {
      if (i > line.begin) span += ctx.gap;
      span += items[i].lengths.hypothetical + items[i].lengths.outer_extra;
    }
    longest = std::max(span, longest);
  }
  return longest;
}

} // namespace cgpui::flex_detail
