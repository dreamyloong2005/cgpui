#include "element_grid_fragment_items_internal.hpp"
#include "element_grid_fragment_projection_internal.hpp"
#include "element_grid_fragment_viewport_internal.hpp"
#include "element_grid_page_sequence_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {
namespace {

Error invalid(const char* reason) { return {ErrorCode::invalid_argument, reason}; }

} // namespace

float FragmentAxis::extent(Rect box) const {
  return width ? box.size.width : box.size.height;
}

float FragmentAxis::start(Rect box, Rect area) const {
  const float delta = width ? box.origin.x - area.origin.x : box.origin.y - area.origin.y;
  return reversed ? extent(area) - delta - extent(box) : delta;
}

Result<double> FragmentAxis::slice(const FragmentItem& item, double position, FragmentWriter& writer,
                                   const FragmentProjection* projected) const {
  if (!std::isfinite(position) || position > 65536.0 * page || writer.flow.slices.size() >= 65536)
    return std::unexpected(invalid("Too many Grid item fragments"));
  // Start overflow belongs to this fragment, not a fictitious previous one.
  auto index = static_cast<std::size_t>(std::floor(std::max(position, fragment_start) / page));
  // CSS Break §4.5: the same absolute position can denote the end of
  // the current page or the start of the next one after a forced break.
  if (position > fragment_start && position == index * static_cast<double>(page) &&
      (!extent(item.bounds) || empty_first_fragment(item, host)))
    --index;
  if (index >= 65536) return std::unexpected(invalid("Too many Grid item fragments"));
  const auto offset = static_cast<float>(position - index * static_cast<double>(page));
  auto& slices = writer.flow.slices;
  const auto emit = [&](std::size_t page_index, Rect clip, float at, bool forced) {
    slices.push_back({writer.path.front(), page_index, clip, at + writer.shift, forced,
                      {writer.path.begin() + 1, writer.path.end()}});
  };
  if (!item.nested) {
    emit(index, item.bounds, offset, false);
    return advance(position, extent(item.bounds));
  }
  const auto& child = projected ? projected->layout : item.nested->layout;
  const auto earliest = projected ? std::span(projected->earliest) : std::span<const std::size_t>{};
  const bool columns = width == (child.writing_mode == GridWritingMode::horizontal_tb);
  const bool flip = columns ? grid_inline_reversed(child.writing_mode, child.rtl)
                            : grid_block_reversed(child.writing_mode);
  // A plain horizontal stack includes any in-flow content overflowing
  // its used block size; the decoration is capped independently.
  const bool overflow = !item.grid && !width && extent(child.content) > extent(item.bounds);
  if (flip != reversed || start(child.content, {{}, item.bounds.size}) != 0 ||
      (!overflow && extent(child.content) != extent(item.bounds)))
    return std::unexpected(invalid("Nested Grid requires matching progression and undecorated block edges"));
  if (item.grid && ((!item.grid->children().empty() && offset < 0) || needs_fragment_viewport(*this, item)))
    return paginate(*item.grid, *item.nested, child, position, writer, earliest);
  // Page sides must be applied after the projected earliest destination,
  // with the parent flow's page index rather than the child's local index.
  const bool pages = host == GridFragmentainer::page;
  const bool lines = item.nested->line_boxes;
  GridClipWindow window{std::max(0.F, -offset)};
  if (std::isfinite(stop) && stop / page <= 65536)
    window.pages = static_cast<std::size_t>(std::max(0., std::round(stop / page) - index));
  auto parts = pages || lines || window.leading || window.pages
      ? grid_clips(child, page, page - std::max(0.F, offset), host, columns, lines, window)
      : child.fragments(page, page - offset, host, columns);
  if (!parts) return std::unexpected(parts.error());
  if (parts->size() + slices.size() > 65536 || index + parts->size() > 65536)
    return std::unexpected(invalid("Too many nested Grid fragments"));
  double end = position;
  const PageSides sides(sequence, child, columns, host);
  const auto points = child.break_points(host, columns);
  std::size_t line = 0, destination = index;
  for (std::size_t n = 0; n < parts->size(); ++n, ++destination) {
    if (n && (*parts)[n-1].forced_after) {
      do { ++line; } while (line < points.size() && points[line] != GridBreak::force);
      if (line + 1 >= points.size()) return std::unexpected(invalid("Missing nested forced boundary"));
      if (!earliest.empty()) destination = std::max(destination, earliest[line]);
      destination = sides.destination(line, destination);
    }
    if (destination * static_cast<double>(page) >= stop) break;
    if (destination >= 65536) return std::unexpected(invalid("Too many nested Grid fragments"));
    const auto& part = (*parts)[n];
    Rect clip = item.bounds;
    if (width) {
      clip.origin.x += part.clip.origin.x;
      clip.size.width = part.clip.size.width;
    } else {
      clip.origin.y += part.clip.origin.y;
      clip.size.height = part.clip.size.height;
    }
    const float at = n ? 0 : offset;
    emit(destination, clip, at, part.forced_after);
    end = advance(destination * static_cast<double>(page) + at, extent(clip));
  }
  return end;
}

} // namespace cgpui::grid_detail
