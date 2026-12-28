#pragma once

#include "cgpui/renderer/text/text_rich_text.hpp"

namespace cgpui {
struct TextDraw;

// Borrows the draw for one pass. Use the shaped cluster's original byte
// offset, not the position-independent key used to cache coverage.
class GlyphForeground {
 public:
  explicit GlyphForeground(const TextDraw& text);
  [[nodiscard]] Color at(std::size_t byte);

 private:
  Color base_;
  std::span<const RichTextRun> runs_;
  const RichTextRun* current_ = nullptr;
};

} // namespace cgpui
