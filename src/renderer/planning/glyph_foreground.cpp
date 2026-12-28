#include "glyph_foreground_internal.hpp"

#include "cgpui/renderer/renderer_commands.hpp"

#include <algorithm>

namespace cgpui {

GlyphForeground::GlyphForeground(const TextDraw& text) : base_(text.color) {
  const auto boundary = [&](std::size_t at) {
    return at == text.content.size() ||
           (at < text.content.size() && (text.content[at] & 0xc0) != 0x80);
  };
  // Raw draws can come from outside the rich-text builder. Never run a
  // binary search on unordered input or apply only a valid-looking prefix.
  std::size_t end = 0;
  for (const auto& run : text.rich_text_runs) {
    if (run.byte_start < end || run.byte_start >= run.byte_end ||
        !boundary(run.byte_start) || !boundary(run.byte_end)) return;
    end = run.byte_end;
  }
  runs_ = text.rich_text_runs;
}

Color GlyphForeground::at(std::size_t byte) {
  if (runs_.empty()) return base_;
  // Visual order is not necessarily byte order (RTL, repeated clusters).
  if (!current_ || byte < current_->byte_start || byte >= current_->byte_end) {
    const auto found = std::ranges::upper_bound(runs_, byte, {}, &RichTextRun::byte_end);
    if (found == runs_.end() || byte < found->byte_start) return base_;
    current_ = &*found;
  }
  return current_->attributes.foreground.value_or(base_);
}

} // namespace cgpui
