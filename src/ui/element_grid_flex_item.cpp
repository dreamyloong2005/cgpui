#include "cgpui/ui/grid_flex_item.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui {

Result<float> grid_flex_hypothetical_size(const GridPlacement& item, GridFlexAxis axis,
                                          float basis, float min_content) {
  const auto invalid = [] {
    return std::unexpected(Error{ErrorCode::invalid_argument, "expected resolved flex item sizes"});
  };
  const auto valid = [](float f) { return std::isfinite(f) && f >= 0; };
  auto s = item.limits;
  if (s.width_floor != GridAreaMinimum::none || s.height_floor != GridAreaMinimum::none) return invalid();
  if (s.width_keyword != GridItemSizing::automatic || s.height_keyword != GridItemSizing::automatic ||
      s.max_width_keyword != GridItemSizing::automatic || s.max_height_keyword != GridItemSizing::automatic ||
      s.min_width_min_content || s.min_height_min_content) return invalid();
  if (item.zeros.width && !s.width) s.width = GridItemLimit{};
  if (item.zeros.height && !s.height) s.height = GridItemLimit{};
  if (item.zeros.min_width && !s.min_width) s.min_width = GridItemLimit{};
  if (item.zeros.min_height && !s.min_height) s.min_height = GridItemLimit{};
  for (const auto* limit : {&s.width, &s.height, &s.min_width, &s.min_height, &s.max_width, &s.max_height})
    if (*limit && ((*limit)->has_percentage() || !valid((*limit)->pixels))) return invalid();
  const bool width = axis == GridFlexAxis::width;
  if (!valid(basis) || !valid(min_content) ||
      (width ? item.min_width_max_content : item.min_height_max_content))
    return invalid();
  const auto& ratio = item.aspect_ratio;
  if (ratio && (!valid(ratio->width) || !valid(ratio->height) ||
                (width ? item.min_height_max_content : item.min_width_max_content)))
    return invalid();

  const auto& minimum = width ? s.min_width : s.min_height;
  const auto& maximum = width ? s.max_width : s.max_height;
  const auto scrollable = width ? item.scrollable_x : item.scrollable_y;
  const auto cap = [](const auto& value) {
    return value ? value->pixels : std::numeric_limits<float>::infinity();
  };
  float floor = minimum ? minimum->pixels : 0;
  if (!minimum && !scrollable.value_or(item.overflow && item.overflow->scrollable())) {
    float suggestion = min_content;
    if (ratio && ratio->width && ratio->height) {
      const auto& preferred = width ? s.height : s.width;
      const auto& low = width ? s.min_height : s.min_width;
      const auto& high = width ? s.max_height : s.max_width;
      const auto transfer = [&](float v) {
        const double scaled = static_cast<double>(v) * (width ? ratio->width : ratio->height) /
                              (width ? ratio->height : ratio->width);
        return scaled > std::numeric_limits<float>::max() ? std::numeric_limits<float>::infinity()
                                                           : static_cast<float>(scaled);
      };
      // A non-replaced flex item takes the larger of the content size
      // suggestion and the transferred size suggestion. Clamp both by
      // cross-axis constraints; as usual a minimum wins over a maximum.
      if (preferred) suggestion = std::max(suggestion, transfer(preferred->pixels));
      if (high) suggestion = std::min(suggestion, transfer(high->pixels));
      if (low) suggestion = std::max(suggestion, transfer(low->pixels));
    }
    floor = std::min({suggestion, cap(width ? s.width : s.height), cap(maximum)});
  }
  const auto used = std::max(floor, std::min(basis, cap(maximum)));
  if (!valid(used)) return invalid();
  return used;
}

} // namespace cgpui
