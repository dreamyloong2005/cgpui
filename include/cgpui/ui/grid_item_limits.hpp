#pragma once
#include "cgpui/ui/grid_calculation.hpp"
#include <optional>

namespace cgpui {

struct GridItemLimit {
  float pixels = 0;
  std::optional<float> percent; // Unlike 0px, even 0% can be cyclic.
  GridCalculation calculation; // Replaces both linear terms when present.
  [[nodiscard]] bool has_percentage() const;
  [[nodiscard]] float resolve(float basis) const;
};
enum class GridItemSizing { automatic, min_content, max_content, fit_content, stretch };
enum class GridAreaMinimum { none, fit_content, stretch };
struct GridItemLimits {
  std::optional<GridItemLimit> min_width, min_height, max_width, max_height;
  std::optional<GridItemLimit> width, height; // Override Style, including authored zero.
  GridItemSizing width_keyword = GridItemSizing::automatic, height_keyword = GridItemSizing::automatic;
  bool min_width_min_content = false, min_height_min_content = false;
  GridItemSizing max_width_keyword = GridItemSizing::automatic, max_height_keyword = GridItemSizing::automatic;
  GridAreaMinimum width_floor = GridAreaMinimum::none, height_floor = GridAreaMinimum::none;
};
} // namespace cgpui
