#include "element_grid_page_sequence_internal.hpp"

namespace cgpui {

Result<std::vector<GridFragment>> GridLayout::fragments(
    float page, float first, GridFragmentainer host, bool columns) const {
  if (host == GridFragmentainer::page) return grid_page_fragments(*this, page, first, {}, columns);
  return grid_detail::grid_clips(*this, page, first, host, columns);
}

Result<std::vector<GridFragment>> grid_page_fragments(const GridLayout& layout, float page, float first,
                                                      GridPageSequence sequence, bool columns) {
  const auto host = GridFragmentainer::page;
  auto parts = grid_detail::grid_clips(layout, page, first, host, columns);
  if (!parts || parts->size() < 2 || layout.item_breaks.empty()) return parts;
  const grid_detail::PageSides sides(sequence, layout, columns, host);
  const auto points = layout.break_points(host, columns);
  const bool width = (layout.writing_mode != GridWritingMode::horizontal_tb) != columns;
  std::vector<GridFragment> result;
  std::size_t line = 0;
  for (const auto& part : *parts) {
    if (!result.empty() && result.back().forced_after) {
      do { ++line; } while (line < points.size() && points[line] != GridBreak::force);
      if (sides.destination(line, result.size()) != result.size()) {
        // The skipped page consumes neither source content nor a gutter.
        auto blank = part;
        const bool reverse = columns ? grid_inline_reversed(layout.writing_mode, layout.rtl)
                                     : grid_block_reversed(layout.writing_mode);
        auto& size = width ? blank.clip.size.width : blank.clip.size.height;
        if (reverse) (width ? blank.clip.origin.x : blank.clip.origin.y) += size;
        size = 0;
        blank.forced_after = false;
        blank.remaining = result.back().remaining;
        result.push_back(blank);
      }
    }
    if (result.size() >= 65536)
      return std::unexpected(Error{ErrorCode::invalid_argument, "Too many Grid pages"});
    result.push_back(part);
  }
  return result;
}

} // namespace cgpui
