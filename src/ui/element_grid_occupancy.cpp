#include "element_grid_occupancy_internal.hpp"
#include "element_grid_model_internal.hpp"

#include <algorithm>
#include <iterator>

namespace cgpui::grid_detail {

void Occupancy::add(const Item& item) {
  for (int r = item.rows.start; r < item.rows.end(); ++r) {
    auto& row = rows_[r];
    int low = item.columns.start, high = item.columns.end();
    auto it = row.lower_bound(low);
    if (it != row.begin() && std::prev(it)->second >= low) --it;
    while (it != row.end() && it->first <= high) {
      low = std::min(low, it->first);
      high = std::max(high, it->second);
      it = row.erase(it);
    }
    row.emplace_hint(it, low, high);
  }
}

Occupancy::Blocker Occupancy::next(const Item& item, bool pinned) const {
  Blocker next{item.columns.start, item.rows.start};
  for (auto r = rows_.lower_bound(item.rows.start);
       r != rows_.end() && r->first < item.rows.end(); ++r) {
    const auto& intervals = r->second;
    auto it = intervals.lower_bound(item.columns.end());
    if (it == intervals.begin()) continue;
    const int end = std::prev(it)->second;
    if (end <= item.columns.start) continue;
    // A pinned column must pass every blocking row. Otherwise we skip
    // starts through the rightmost blocker and remember the first row
    // where *that same blocker* no longer prevents those starts.
    if (pinned || end >= next.column) next = {end, r->first + 1};
  }
  return next;
}

} // namespace cgpui::grid_detail
