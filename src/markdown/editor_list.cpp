#include "editor_internal.hpp"
#include "block_prefix_internal.hpp"
#include "document_internal.hpp"

namespace cgpui::markdown {
namespace {

std::optional<detail::BlockPrefix> prefix_at(const Document& doc, std::size_t row) {
  // The caret can be at EOF, where block_at(head) is deliberately empty.
  const auto block = doc.block_at(doc.line_start(row));
  if (!block) return {};
  return detail::block_prefix(doc.line(row), block->kind);
}

// Preserve leading zeroes, separator and indentation. Refuse a ten-digit
// successor: the document scanner would treat it as a paragraph.
bool increment(std::string& marker, const detail::BlockPrefix& prefix) {
  if (prefix.start == prefix.punctuation) return true;
  for (auto i = prefix.punctuation; i > prefix.start;) {
    auto& digit = marker[--i];
    if (digit != '9') {
      ++digit;
      return true;
    }
    digit = '0';
  }
  if (prefix.punctuation - prefix.start >= 9) return false;
  marker.insert(prefix.start, 1, '1');
  return true;
}

} // namespace

std::optional<std::string> detail::next_marker(std::string_view line, const BlockPrefix& prefix) {
  std::string marker(line.substr(0, prefix.content));
  if (prefix.task) marker[prefix.first_end + 1] = ' ';
  if (!increment(marker, prefix)) return {};
  return marker;
}

bool Editor::continue_block() {
  return continue_at(head());
}

bool Editor::continue_at(std::size_t at) {
  if (head() != anchor() || state_->selection.range) return false;
  const auto& doc = document();
  const auto row = doc.line_at(at);
  const auto prefix = prefix_at(doc, row);
  if (!prefix || at < doc.line_start(row) + prefix->content) return false;
  const auto line = doc.line(row);
  if (prefix->content == line.size()) return remove_block_prefix();

  auto marker = detail::next_marker(line, *prefix);
  if (!marker) return false;
  // The caret is already a grapheme boundary. Insert only ASCII and a
  // line ending; leave the rest of the line in place even on long items.
  marker->insert(0, detail::line_ending(doc, row));
  const auto after = at + marker->size();
  return state_->commit(at, at, *marker, {after, after});
}

bool Editor::remove_block_prefix() {
  if (head() != anchor() || state_->selection.range) return false;
  const auto& doc = document();
  const auto row = doc.line_at(head());
  const auto start = doc.line_start(row);
  const auto prefix = prefix_at(doc, row);
  if (!prefix || head() != start + prefix->content || detail::exposes_fence(doc, head())) return false;
  const auto line = doc.line(row);
  const auto count = prefix->list ? prefix->content : prefix->first_end;
  const auto from = start + prefix->indent;
  // Removing the last byte between a bare CR and LF would join two
  // independent breaks and discard the empty row.
  if (from == start && count == line.size() && start && doc.source()[start - 1] == '\r' &&
      doc.source().substr(head()).starts_with('\n')) return false;
  const auto caret = head() - count + prefix->indent;
  return state_->commit(from, start + count, {}, {caret, caret});
}

} // namespace cgpui::markdown
