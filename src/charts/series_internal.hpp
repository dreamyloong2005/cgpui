#pragma once

#include "cgpui/charts/series.hpp"

#include <array>

namespace cgpui::charts {

struct Series::State {
  struct Block {
    std::size_t low = 0;
    std::size_t high = 0;
    std::size_t finite = 0;
  };
  struct Level {
    std::size_t width;
    std::vector<Block> blocks;
  };

  std::vector<Sample> points;
  std::uint64_t version = 0;
  // A coarse block spanning a column boundary can still use fine blocks.
  std::array<Level, 2> levels{{{128, {}}, {16, {}}}};
};

} // namespace cgpui::charts
