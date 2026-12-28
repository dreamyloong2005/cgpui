#pragma once

#include "cgpui/pdf/provider.hpp"
#include "reader_hit_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <vector>

namespace cgpui::pdf::detail {

inline constexpr std::size_t selection_bytes = 1024 * 1024;
inline constexpr std::size_t selection_boxes = 65'536;
inline constexpr std::size_t selection_pages = 8;

// Ordinals, not inferred coordinates: distinct glyphs may have identical
// ink, and a single glyph may cover several UTF-8 scalars.
struct BoxRange {
  static constexpr auto last = selection_boxes;
  std::size_t anchor, head;
};

struct BoxCursor {
  std::size_t index = 0, count = 0;
  Rect ink{};
};

struct SelectedPage {
  std::uint32_t page = 0;
  std::size_t begin = 0, end = 0; // half-open UTF-8 byte range within this page
  std::vector<Rect> boxes;
};

struct SelectionResult {
  std::string text;
  std::vector<SelectedPage> pages;
  BoxCursor anchor, head; // gesture order, even for a reverse pointer drag
};

// Supply the inclusive page interval in document order, even on reverse
// drags. Both endpoint glyphs are included. A wholly blank interval returns
// no selection; otherwise empty pages preserve their page separators.
[[nodiscard]] PdfResult<SelectionResult> select_range(
    std::span<const PdfTextLayer> layers, PageTarget anchor, PageTarget head, std::stop_token stop,
    std::optional<BoxRange> keys = {});

} // namespace cgpui::pdf::detail
