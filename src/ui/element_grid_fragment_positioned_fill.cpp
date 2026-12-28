#include "element_grid_fragment_absolute_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

Result<void> extend_positioned_fill(const FragmentAxis& axis, FragmentWriter& writer, double at, double end) {
  auto& flow = writer.flow;
  const auto source = flow.slices.size() - 1;
  const double page = axis.page;
  end = std::min(end, axis.stop);
  while (at < end) {
    const double index = std::floor(std::max(axis.fragment_start, at) / page);
    if (!(index >= 0 && index < 65536) || flow.background_fills.size() >= 65536)
      return std::unexpected(Error{ErrorCode::invalid_argument, "Too many positioned background fragments"});
    const auto next = std::min(end, (index + 1) * page);
    flow.background_fills.push_back({source, static_cast<std::size_t>(index),
        static_cast<float>(at - index * page) + writer.shift, static_cast<float>(next - at)});
    at = next;
  }
  writer.overflow = std::max(writer.overflow, end);
  return {};
}

} // namespace cgpui::grid_detail
