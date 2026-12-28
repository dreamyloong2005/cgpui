#pragma once

#include "cgpui/core/geometry.hpp"
#include <vector>

namespace grid_wpt {

// ASCII Latin words form one LTR bidi run per line inside an RTL block.
// Move the run as a whole; do not reverse letters or inter-word spaces.
inline void align_rtl_lines(std::vector<cgpui::Rect>& runs, bool vertical, float extent) {
  const auto line = [vertical](const auto& r) { return vertical ? r.origin.x : r.origin.y; };
  for (auto first = runs.begin(); first != runs.end();) {
    auto end = first + 1;
    while (end != runs.end() && line(*end) == line(*first)) ++end;
    const auto& last = *(end - 1);
    const float shift = extent - (vertical ? last.origin.y + last.size.height : last.origin.x + last.size.width);
    for (; first != end; ++first)
      (vertical ? first->origin.y : first->origin.x) += shift;
  }
}

} // namespace grid_wpt
