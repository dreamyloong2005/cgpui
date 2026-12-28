#pragma once

#include <limits>
#include <span>
#include <vector>

namespace cgpui::flex_detail {

// Flexbox §9.7, one line. All main sizes are content-box sizes; the
// unclamped base may be negative. outer_extra includes padding, borders
// and signed non-auto margins. Automatic minimums have already been resolved.
struct LengthItem {
  float base = 0;
  float hypothetical = 0;
  float minimum = 0;
  float maximum = std::numeric_limits<float>::infinity();
  float outer_extra = 0;
  float grow = 0;
  float shrink = 1;
};

// available is the inner main size minus all fixed gaps (possibly negative).
// An indefinite line retains hypothetical sizes. Results are in input order.
[[nodiscard]] std::vector<float> resolve_lengths(std::span<const LengthItem> items, float available);

} // namespace cgpui::flex_detail
