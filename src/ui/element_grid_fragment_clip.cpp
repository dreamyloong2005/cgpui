#include "element_grid_fragment_viewport_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

void FragmentViewport::clip(const FragmentAxis& axis, GridFragmentFlow& flow) const {
  const double page = axis.page;
  const auto trim = [&](std::size_t index, float& offset, float& length, float* origin) {
    const double at = index * page + offset;
    const double first = std::max(at, start), last = std::min(at + length, end);
    if (first >= last && (length || at < start || at >= end)) return false;
    if (origin) *origin += static_cast<float>(axis.reversed ? at + length - last : first - at);
    offset = static_cast<float>(first - index * page);
    length = static_cast<float>(last - first);
    return true;
  };
  auto& slices = flow.slices;
  std::vector<std::size_t> remap;
  if (flow.background_fills.size() > first_fill) remap.resize(slices.size() - first_slice, slices.size());
  auto next = first_slice;
  for (auto i = first_slice; i < slices.size(); ++i) {
    auto& s = slices[i];
    auto& r = s.clip;
    if (across) {
      auto& x = axis.width ? r.origin.y : r.origin.x;
      auto& w = axis.width ? r.size.height : r.size.width;
      const auto edge = std::min(x + w, cross + breadth);
      x = std::max(cross, x);
      if (edge <= x) continue;
      w = edge - x;
    }
    if (along) {
      auto& y = axis.width ? r.origin.x : r.origin.y;
      auto& h = axis.width ? r.size.width : r.size.height;
      if (!trim(s.page_index, s.offset, h, &y)) continue;
      if ((s.page_index + 1) * page >= end) s.forced_after = false;
    }
    if (!remap.empty()) remap[i - first_slice] = next;
    if (i != next) slices[next] = std::move(s);
    ++next;
  }
  slices.resize(next);
  auto& fills = flow.background_fills;
  auto out = first_fill;
  for (auto i = first_fill; i < fills.size(); ++i) {
    auto f = fills[i];
    f.slice_index = remap[f.slice_index - first_slice];
    if (f.slice_index >= next || (along && !trim(f.page_index, f.offset, f.extent, nullptr))) continue;
    fills[out++] = f;
  }
  fills.resize(out);
}

} // namespace cgpui::grid_detail
