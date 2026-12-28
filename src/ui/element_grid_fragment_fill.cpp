#include "element_grid_fragment_fill_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <typeinfo>

namespace cgpui::grid_detail {

// CSS Break §§2.1, 5.3: a break grows the contents, not a fixed-size box.
float box_limit(const StyledElement& box, bool width, float basis, float used) {
  if (preferred_item_size(box.grid_placement(), box.style(), width, basis)) return used;
  std::optional<Style> resolved;
  const auto* style = limited_style(box, width ? Size{basis, 0} : Size{0, basis}, resolved);
  return std::max(used, width ? style->max_size.width : style->max_size.height);
}

void FragmentFills::record(const Element& child, const FragmentItem& item,
                           std::size_t first, double start, double end, bool stretch, bool rigid) {
  if (typeid(child) != typeid(StyledElement) || first == writer.flow.slices.size()) return;
  const auto& box = static_cast<const StyledElement&>(child);
  const auto length = axis.extent(item.bounds);
  if (!stretch && !item.nested) return;
  const auto limit = start + (rigid ? length : box_limit(box, axis.width, item.size, length));
  if (limit <= start + length && !item.nested) return;
  blocks.push_back({first, writer.flow.slices.size()-1, writer.shift + item.shift,
                    stretch ? limit : std::min(limit, end), stretch, item.nested != nullptr});
}

// For a solid background the extra area is just the unpainted tail
// after a cut, or the continuation of a stretched peer. Keep the source
// clips intact: extending one would expose/duplicate unbroken descendants.
Result<double> FragmentFills::finish(double end, double continuous_end) const {
  const double page = axis.page;
  auto& fills = writer.flow.background_fills;
  for (const auto& block : blocks) {
    if (!block.internal && end <= continuous_end) continue;
    const double stop = std::min({end, block.stop, axis.stop});
    for (auto i = block.first; i <= block.last; ++i) {
      const auto& s = writer.flow.slices[i];
      // A clipped final continuation can leave a gap even without
      // stretch. A non-stretch block's stop is its own capped end.
      const bool tail = i == block.last && (block.stretch || block.internal);
      // A natural continuation also leaves a background behind.
      // A zero-length deferral, unlike a forced cut, paints nothing.
      const bool continued = block.internal && i < block.last && axis.extent(s.clip) > 0;
      if (!tail && !s.forced_after && !continued) continue;
      auto index = s.page_index;
      double within = s.offset - block.shift + axis.extent(s.clip);
      // A side-specific cut can leave a completely blank intervening page.
      do {
        const auto edge = std::min(page, stop - index * page);
        if (edge > within) {
          if (fills.size() >= 65536 || index >= 65536)
            return std::unexpected(Error{ErrorCode::invalid_argument, "Too many Grid background fragments"});
          fills.push_back({i, index, static_cast<float>(within) + block.shift, static_cast<float>(edge - within)});
        }
        within = 0;
      } while (tail && ++index * page < stop);
    }
  }
  return end;
}

} // namespace cgpui::grid_detail
