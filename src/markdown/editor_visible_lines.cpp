#include "editor_visible_lines_internal.hpp"
#include "editor_visible_internal.hpp"
#include "block_prefix_internal.hpp"
#include "document_internal.hpp"
#include "heading_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown::detail {
namespace {
using Text = std::string_view;
using enum BlockKind;

// An inline round trip cannot detect an exposed fence, a list marker
// swallowed by the previous block, or hashes treated as a title suffix.
bool shape(Text line, BreakLine part, bool follows_list) {
  if (line.size() > line_budget) return false;
  if (part.kind == blank) return line.find_first_not_of(" \t") == Text::npos;
  if (part.kind == paragraph)
    return line.empty() || (paragraph_line(line) && !(follows_list && nested_marker(line)));
  const auto offset = part.prefix.size();
  if (part.kind == heading) {
    // A bare # is a heading, but #word is a paragraph.
    if (part.prefix.ends_with('#') && !part.body.empty()) return false;
    const auto title = heading_parts(line);
    if (part.body.empty()) return title.begin == title.end;
    return title.begin == offset && title.end == offset + part.body.size();
  }
  if (part.kind == list && !follows_list && nested_marker(line)) return false;
  const auto prefix = block_prefix(line, part.kind);
  return prefix && prefix->content == offset &&
         !expanded_preview(line, {part.row, part.kind, offset, part.body});
}

// Test the new adjacency and both unchanged neighbours. The old second
// row need not have immediately followed the first one.
bool table_seam(const Document& doc, std::size_t first, std::size_t last, Text left, std::optional<Text> right) {
  const auto matches = [](Text top, Text bottom) {
    const auto columns = table_columns(top);
    return columns && table_columns(bottom, true) == columns;
  };
  if (paragraph_line(left)) {
    if (promotes_previous_row(doc, first, left) || matches(left, right.value_or(doc.line(last + 1)))) return true;
    if (first && table_columns(left) && doc.block_at(doc.line_start(first) - 1)->kind == table)
      return true;
  }
  return right && paragraph_line(*right) && matches(*right, doc.line(last + 1));
}

// Closing hashes can consume an empty title's caret. Bare markers
// need a separator before typing, except for a quote.
bool editable_start(BreakLine part) {
  return !part.body.empty() || part.prefix.empty() ||
         ((part.kind != heading || part.suffix.empty()) && Text(" \t>").contains(part.prefix.back()));
}

std::optional<std::string> keep(const Document& doc, InlineScope scope, std::size_t pos, bool left) {
  const auto base = doc.line_start(scope.row) + scope.offset;
  if (pos < base || pos > base + scope.body.size()) return {};
  const auto raw = pos - base;
  const VisibleText view(scope.body);
  const auto at = view.display(raw);
  // A source search may leave an endpoint inside an invisible URL or
  // delimiter. Only a real glyph edge or a complete raw seam is editable.
  if (!(at && view.bytes[at - 1] + 1 == raw) &&
      !(at < view.text.size() && view.start(at) == raw) && view.split(raw) != raw) return {};
  if (at == 0 || at == view.text.size())
    return std::string((left ? at != 0 : at == 0) ? scope.body : Text{});
  return view.portion(at, left);
}
} // namespace

BreakLine retained_line(const Document& doc, InlineScope scope, Text body) {
  const auto old = doc.line(scope.row);
  return {scope.row, scope.kind, old.substr(0, scope.offset), body,
          old.substr(scope.offset + scope.body.size())};
}

std::optional<BrokenLines> join_lines(const Document& doc, BreakLine left, BreakLine right, bool reopen) {
  const auto start = doc.line_start(left.row);
  const auto end = doc.line_start(right.row) + doc.line(right.row).size();
  const auto ending = line_ending(doc, left.row);
  std::string first(left.prefix), second(right.prefix);
  first.append(left.body).append(left.suffix);
  second.append(right.body).append(right.suffix);
  if (!shape(first, left, start && doc.block_at(start - 1)->kind == list) ||
      !shape(second, right, left.kind == list) ||
      table_seam(doc, left.row, right.row, first, second)) return {};
  if (!editable_start(right)) return {};
  if (first.empty() && start && ending == "\n" && doc.source()[start - 1] == '\r') return {};
  if (second.empty() && ending == "\r" && doc.source().substr(end).starts_with('\n')) return {};

  // Only enter reopened markup. On an existing seam Backspace must
  // still be able to remove a freshly inserted list prefix.
  auto caret = right.prefix.size();
  if (reopen && !right.body.empty()) {
    const VisibleText tail(right.body);
    if (tail.bytes.empty()) return {};
    caret += tail.start(0);
  }
  if (!valid_table_field(second, {caret, caret})) return {};
  first.append(ending);
  const auto after = first.size() + caret;
  first.append(second);
  return BrokenLines{std::move(first), after};
}

bool merged_shape(const Document& doc, BreakLine part, InlineScope last, Text line) {
  const auto start = doc.line_start(part.row);
  if (part.kind == blank && !line.empty()) part.kind = paragraph;
  if ((part.kind == list) != (last.kind == list) && nested_item(doc, last.row + 1)) return false;
  if (line.empty() && start && doc.source()[start - 1] == '\r' &&
      doc.source().substr(doc.line_start(last.row) + doc.line(last.row).size()).starts_with('\n')) return false;
  return editable_start(part) && shape(line, part, start && doc.block_at(start - 1)->kind == list) &&
         !table_seam(doc, part.row, last.row, line, {});
}

std::optional<RetainedLines> retain_selection(const Document& doc, std::size_t a, std::size_t b) {
  const auto first = visible_scope(doc, doc.line_at(a), a);
  const auto last = visible_scope(doc, doc.line_at(b), b);
  if (!first || !last || first->kind == table || last->kind == table) return {};
  // Walk only the affected block index, not every character or every
  // row of a large, fully selected paragraph.
  const auto blocks = doc.blocks();
  auto block = std::ranges::upper_bound(blocks, a, {}, &Block::end);
  for (; block != blocks.end() && block->begin < b; ++block)
    if (block->kind == fence || block->kind == table) return {};

  auto left = keep(doc, *first, a, true);
  auto right = keep(doc, *last, b, false);
  if (!left || !right) return {};
  return RetainedLines{*first, *last, std::move(*left), std::move(*right)};
}

std::optional<BrokenLines> break_selection(const Document& doc, std::size_t a, std::size_t b) {
  const auto pair = retain_selection(doc, a, b);
  if (!pair) return {};
  return join_lines(doc, retained_line(doc, pair->first, pair->left),
                    retained_line(doc, pair->last, pair->right), true);
}

} // namespace cgpui::markdown::detail
