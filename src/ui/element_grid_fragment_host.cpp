#include "element_grid_fragment_host_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

// A clipped ancestor bounds the fragmentainers that its descendants
// can generate. It does not size the Grid or resolve its percentages.
Result<void> FragmentHost::limit(const FragmentAxis& axis, FragmentWriter& writer) const {
  auto& flow = writer.flow;
  if (viewport.along) {
    viewport.clip(axis, flow);
    writer.overflow = std::min(writer.overflow, viewport.end);
    const auto pages = std::ceil(std::clamp(viewport.end / axis.page, 0., 65536.));
    flow.page_count = std::min(flow.page_count, static_cast<std::size_t>(pages));
  }
  if (!(writer.overflow / axis.page <= 65536))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Too many Grid background fragments"});
  flow.overflow_extent = writer.overflow - viewport.start;
  flow.page_count = std::max(flow.page_count, static_cast<std::size_t>(std::ceil(writer.overflow / axis.page)));
  // A forced cut can leave a zero-size final track on the next page.
  for (const auto& slice : flow.slices)
    flow.page_count = std::max(flow.page_count, slice.page_index + 1);
  return {};
}

} // namespace cgpui::grid_detail
