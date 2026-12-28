#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace cgpui::flex_detail {

struct Line;

// The supplied lines are the greedy partition of nonnegative item sizes.
void balance_lines(std::span<const double> sizes, double gap, double capacity,
                   std::size_t count, std::vector<Line>& lines);

} // namespace cgpui::flex_detail
