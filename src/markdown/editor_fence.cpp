#include "editor_internal.hpp"
#include "document_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {
using Text = std::string_view;

std::size_t content_end(const Document& doc, std::size_t row) {
  return doc.line_start(row) + doc.line(row).size();
}

bool joins_breaks(Text before, Text middle, Text after) {
  if (middle.empty()) return before.ends_with('\r') && after.starts_with('\n');
  return (before.ends_with('\r') && middle.starts_with('\n')) ||
         (middle.ends_with('\r') && after.starts_with('\n'));
}
} // namespace

bool Editor::toggle_code_fence() {
  if (state_->selection.range) return false;
  const auto& doc = document();
  const auto source = doc.source();
  const auto [left, right] = std::minmax({anchor(), head()});
  const auto first = doc.line_at(left);
  const auto last = doc.line_at(right - (right > left));
  const auto begin = doc.line_start(first);
  const auto blocks = doc.blocks();
  const auto block = std::ranges::upper_bound(blocks, begin, {}, &Block::end);
  if (block == blocks.end() && detail::in_open_fence(doc)) return false;

  if (block != blocks.end() && block->kind == BlockKind::fence) {
    if (right > block->end || (block->end == source.size() && detail::in_open_fence(doc))) return false;
    const auto open = doc.line_at(block->begin);
    const auto close = doc.line_at(block->end - 1);
    const auto end = content_end(doc, close);
    if (end - block->begin > State::batch_bytes) return false;
    // Never expose a marker inside the literal body that could swallow
    // later blocks when reparsed as Markdown.
    for (auto row = open + 1; row < close; ++row)
      if (detail::opens_fence(doc.line(row))) return false;
    const auto start = doc.line_start(open + 1);
    const auto finish = close == open + 1 ? start : content_end(doc, close - 1);
    const auto body = source.substr(start, finish - start);
    if (joins_breaks(source.substr(0, block->begin), body, source.substr(end))) return false;
    const auto remap = [&](std::size_t pos) {
      // A selection ending at the closing marker's line start includes
      // the body's last line break. Keep that break selected, if present.
      if (pos == right && left < doc.line_start(close) && right >= doc.line_start(close))
        return block->begin + body.size() + (block->end - end);
      return block->begin + (std::clamp(pos, start, finish) - start);
    };
    return state_->commit(block->begin, end, body, {remap(anchor()), remap(head())});
  }

  const auto end = content_end(doc, last);
  const auto first_break = detail::line_ending(doc, first), last_break = detail::line_ending(doc, last);
  const auto overhead = 6 + first_break.size() + last_break.size();
  if (end - begin > State::batch_bytes - overhead) return false;
  // Do not cut a table or an existing fence in half. Walk blocks, not
  // individual rows of a potentially very long paragraph.
  const auto last_start = doc.line_start(last);
  for (auto current = block; current != blocks.end() && current->begin <= last_start; ++current) {
    if (current->kind == BlockKind::table || current->kind == BlockKind::fence) return false;
  }
  std::string wrapped;
  wrapped.reserve(end - begin + overhead);
  wrapped.append("```").append(first_break);
  const auto shift = wrapped.size();
  wrapped.append(source.substr(begin, end - begin)).append(last_break).append("```");
  return state_->commit(begin, end, wrapped, {anchor() + shift, head() + shift});
}

} // namespace cgpui::markdown
