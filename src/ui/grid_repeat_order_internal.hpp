#pragma once

#include "cgpui/ui/grid_template.hpp"

#include <span>

namespace cgpui::grid_detail {

// The computed section order may differ from the insertion vector's
// storage order. Retain indices so a frame can update a copy in place.
class RepeatOrder {
 public:
  RepeatOrder(const GridTemplate& grid, bool columns);
  RepeatOrder(std::span<const GridRepeat> groups, std::size_t limit);
  [[nodiscard]] std::size_t size() const { return count_; }
  [[nodiscard]] std::size_t operator[](std::size_t i) const {
    return indices_.empty() ? i : indices_[i];
  }

 private:
  std::size_t count_;
  std::vector<std::size_t> indices_;
};

} // namespace cgpui::grid_detail
