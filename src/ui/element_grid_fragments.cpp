#include "element_grid_page_sequence_internal.hpp"
#include "element_grid_breaks_internal.hpp"
#include "element_grid_fragment_cuts_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<std::vector<GridFragment>> GridLayout::fragments(float page) const {
  return fragments(page, page);
}

Result<std::vector<GridFragment>> grid_detail::grid_clips(
    const GridLayout& layout, float page, float first, GridFragmentainer host, bool columns_axis, bool lines,
    GridClipWindow window) {
  const auto writing_mode = layout.writing_mode;
  const auto rtl = layout.rtl;
  const auto& content = layout.content;
  const bool vertical = (writing_mode != GridWritingMode::horizontal_tb) != columns_axis;
  const bool reverse = columns_axis ? grid_inline_reversed(writing_mode, rtl) : grid_block_reversed(writing_mode);
  const auto& tracks = columns_axis ? layout.columns : layout.rows;
  const bool cached = !columns_axis && host == GridFragmentainer::page;
  const auto other = cached ? std::vector<GridBreak>{} : layout.break_points(host, columns_axis);
  const auto& points = cached ? layout.row_breaks : other;
  const float extent = vertical ? content.size.width : content.size.height;
  const auto count = tracks.sizes.size();
  if (!(page > 0 && first >= 0 && first <= page) || !std::isfinite(page) ||
      !std::isfinite(extent) || extent < 0 || count != tracks.offsets.size() || points.size() != count + 1)
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid grid fragmentation input"});
  for (std::size_t i = 0; i < count; ++i)
    if (!(tracks.sizes[i] >= 0) || !std::isfinite(tracks.offsets[i] + tracks.sizes[i]))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid grid fragment track"});

  // CSS Break §4 floors a fragmentainer, not a partially filled page's remaining space.
  if (page == first) first = std::max(1.0F, page);
  page = std::max(1.0F, page);
  const bool avoid_edges = grid_detail::avoid_inside(layout.container_breaks, host);
  std::vector<GridFragment> result;
  FragmentCuts cuts{tracks, points, extent, layout.monolithic, avoid_edges, lines, layout.container_breaks};
  float start = 0;
  do {
    if (window.pages && result.size() >= *window.pages) break;
    const float room = result.empty() ? first + window.leading : page;
    auto cut = cuts.choose(start, room, page);
    if (window.pages && result.size() + 1 == *window.pages && !cut.forced) {
      // No further fragmentainer can be generated past a clipping
      // ancestor. Keep all visible source on its last page.
      const float end = std::min(extent, start + room);
      cut = {end, end};
    }
    if ((!cut.forced && room == page && cut.resume <= start && start < extent) || result.size() >= 65536)
      return std::unexpected(Error{ErrorCode::invalid_argument, "Too many grid fragments"});
    Rect clip = content;
    const float shift = reverse ? extent - cut.end : start;
    if (vertical) {
      clip.origin.x += shift;
      clip.size.width = cut.end - start;
    } else {
      clip.origin.y += shift;
      clip.size.height = cut.end - start;
    }
    result.push_back({clip, start, extent - cut.resume, cut.forced});
    start = cut.resume;
  } while (start < extent || result.back().forced_after);
  return result;
}

} // namespace cgpui
