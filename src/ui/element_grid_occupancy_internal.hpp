#pragma once

#include <map>

namespace cgpui::grid_detail {
struct Item;

// Disjoint occupied intervals per row. Sparse coordinates do not
// allocate a full grid.
class Occupancy {
 public:
  struct Blocker {
    int column, row;
  };

  void add(const Item& item);
  [[nodiscard]] Blocker next(const Item& item, bool pinned = false) const;

 private:
  std::map<int, std::map<int, int>> rows_;
};
} // namespace cgpui::grid_detail
