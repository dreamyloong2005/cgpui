#include "document_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
std::span<const Block> Document::blocks() const { return blocks_; }
std::size_t Document::parsed_blocks() const { return parsed_; }

std::optional<Block> Document::block_at(std::size_t byte) const {
  const auto it = std::ranges::upper_bound(blocks_, byte, {}, &Block::end);
  if (it == blocks_.end()) return {};
  return *it;
}
} // namespace cgpui::markdown

namespace cgpui::markdown::detail {
namespace {
using enum BlockKind;
using Text = std::string_view;

Text trim_line(Text text) {
  text = text.substr(0, text.find_last_not_of(" \t") + 1);
  for (int i = 0; i < 3 && text.starts_with(' '); ++i) text.remove_prefix(1);
  return text;
}

std::size_t run(Text text) {
  std::size_t n = 1;
  while (n < text.size() && text[n] == text[0]) ++n;
  return n;
}

bool separated(Text text, std::size_t marker) {
  return text.size() == marker || text[marker] == ' ' || text[marker] == '\t';
}

BlockKind kind(Text text) {
  if (text.empty()) return blank;
  switch (text.front()) {
    case '>': return quote;
    case '#': {
      const auto n = run(text);
      if (n <= 6 && separated(text, n)) return heading;
      break;
    }
    case '~': case '`': {
      const auto n = run(text);
      if (n >= 3 && (text.front() == '~' || !text.substr(n).contains('`'))) return fence;
      break;
    }
    default: if (list_marker(text)) return list;
  }
  return paragraph;
}

bool table_start(const Document& doc, Text header, std::size_t rule) {
  if (rule >= doc.line_count()) return false;
  const auto n = table_columns(header);
  return n && table_columns(trim_line(doc.line(rule)), true) == n;
}

} // namespace

std::optional<std::size_t> list_marker(Text text) {
  const auto n = text.substr(0, 10).find_first_not_of("0123456789");
  if (n == Text::npos || !(n ? Text(".)") : Text("*+-")).contains(text[n])) return {};
  if (n + 1 < text.size() && text[n + 1] != ' ' && text[n + 1] != '\t') return {};
  return n;
}

bool table_header(const Document& doc, std::size_t row) {
  return table_start(doc, trim_line(doc.line(row)), row + 1);
}

bool paragraph_line(Text text) { return kind(trim_line(text)) == BlockKind::paragraph; }

bool promotes_previous_row(const Document& doc, std::size_t row, Text header) {
  if (!row) return false;
  const auto columns = table_columns(header, true);
  if (!columns) return false;
  // A deeply indented list item is a paragraph candidate before list
  // context is applied. A matching rule would take precedence over it.
  const auto previous = doc.line(row - 1);
  return paragraph_line(previous) && table_columns(previous) == columns;
}

std::optional<std::size_t> table_row_end(const Document& doc, std::size_t row) {
  const auto text = trim_line(doc.line(row));
  if (kind(text) != BlockKind::paragraph || !table_columns(text)) return {};
  return doc.line_start(row + 1);
}

bool nested_item(const Document& doc, std::size_t row) {
  const auto line = doc.line(row);
  if (!line.starts_with("    ")) return false;
  const auto first = trim_line(line);
  const auto marker = first.find_first_not_of(' ');
  return marker != Text::npos && list_marker(first.substr(marker)) && !table_start(doc, first, row + 1);
}

bool opens_fence(Text text) { return kind(trim_line(text)) == BlockKind::fence; }

bool in_open_fence(const Document& doc) {
  if (doc.blocks().empty() || doc.blocks().back().kind != BlockKind::fence) return false;
  const auto row = doc.line_at(doc.blocks().back().begin);
  if (doc.line_start(row + 1) == doc.source().size()) return true;
  const auto first = trim_line(doc.line(row));
  const auto last = trim_line(doc.line(doc.line_at(doc.source().size() - 1)));
  const auto marker = first.substr(0, run(first));
  return !last.starts_with(marker) || run(last) != last.size();
}

Block scan_block(const Document& doc, std::size_t& row, bool follows_list) {
  // The physical line index is already current, even during a splice.
  // Consume rows in order without searching the same bytes for CR/LF.
  const auto begin = doc.line_start(row);
  const auto first = trim_line(doc.line(row++));
  const auto type = kind(first);
  auto end = doc.line_start(row);
  const auto size = doc.source().size();
  if (type == BlockKind::fence) {
    const auto marker = first.substr(0, run(first));
    while (end < size) {
      const auto next = trim_line(doc.line(row++));
      end = doc.line_start(row);
      if (next.starts_with(marker) && run(next) == next.size()) break;
    }
  } else if (type == BlockKind::paragraph) {
    if (table_start(doc, first, row)) {
      end = doc.line_start(++row);
      while (const auto next = table_row_end(doc, row)) {
        end = *next;
        ++row;
      }
      return {0, BlockKind::table, begin, end};
    }
    if (follows_list && first.starts_with(' ') &&
        list_marker(first.substr(first.find_first_not_of(' ')))) {
      return {0, BlockKind::list, begin, end};
    }
    while (end < size) {
      const auto next = trim_line(doc.line(row));
      if (kind(next) != BlockKind::paragraph || table_start(doc, next, row + 1)) break;
      end = doc.line_start(++row);
    }
  }
  return {0, type, begin, end};
}

} // namespace cgpui::markdown::detail
