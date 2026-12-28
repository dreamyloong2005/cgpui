#include "grid_repeat_order_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

RepeatOrder::RepeatOrder(const GridTemplate& grid, bool columns)
    : RepeatOrder(columns ? grid.column_repeats : grid.row_repeats,
                  (columns ? grid.subgrid_columns : grid.subgrid_rows)
                    ? (columns ? grid.column_names : grid.row_names).size()
                    : (columns ? grid.columns : grid.rows).size()) {}

RepeatOrder::RepeatOrder(std::span<const GridRepeat> groups, std::size_t limit)
    : count_(groups.size()) {
  // CSS lists arrive in order. Avoid allocating for that common case.
  if (groups.empty() || (groups.front().before >= 0 &&
      static_cast<std::size_t>(groups.back().before) <= limit &&
      std::ranges::is_sorted(groups, {}, &GridRepeat::before))) return;
  for (std::size_t i = 0; i < groups.size(); ++i)
    if (static_cast<std::size_t>(groups[i].before) <= limit) indices_.push_back(i);
  std::ranges::stable_sort(indices_, {}, [&](std::size_t i) { return groups[i].before; });
  count_ = indices_.size();
}

} // namespace cgpui::grid_detail
