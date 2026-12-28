#pragma once

#include "cgpui/core/geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cgpui::pdf {

struct PdfTextBox {
  std::size_t begin, end; // half-open UTF-8 byte offsets in PdfTextLayer::text
  Rect bounds; // top-left normalized coordinates before user rotation
};

// Sorted by byte range, not screen position. Spaces and line breaks can
// lack geometry; they remain in the copied text between selected glyphs.
struct PdfTextLayer {
  std::string text;
  std::vector<PdfTextBox> boxes;
};

enum class SelectionPhase { idle, loading, ready, no_text, error };

struct SelectionStatus {
  bool enabled = false;
  SelectionPhase phase = SelectionPhase::idle;
  std::uint32_t first_page = 0, last_page = 0; // inclusive, zero-based
  std::size_t bytes = 0, rectangles = 0;
  std::string error;
};

} // namespace cgpui::pdf
