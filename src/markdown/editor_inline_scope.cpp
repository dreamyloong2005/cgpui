#include "editor_inline_scope_internal.hpp"
#include "block_prefix_internal.hpp"
#include "document_internal.hpp"
#include "heading_internal.hpp"
#include "table_internal.hpp"

namespace cgpui::markdown::detail {
namespace {
using Text = std::string_view;
using enum BlockKind;

// Formatting sees precisely one preview fragment, not the surrounding
// Markdown scaffolding. Never parse a clipped slice as an entire line.
std::optional<LineWindow> fragment(const Document& doc, std::size_t row, BlockKind kind,
                                   std::size_t position) {
  const auto line = doc.line(row);
  if (kind == heading) {
    const auto title = heading_parts(line);
    return LineWindow{title.begin, title.end};
  }
  if (kind == table) {
    const auto cell = cell_at(doc, position);
    if (!cell) return {};
    const auto start = doc.line_start(row);
    return LineWindow{cell->begin - start, cell->end - start};
  }
  if (kind == paragraph || kind == blank) return LineWindow{0, line.size()};
  if (const auto item = block_prefix(line, kind))
    return LineWindow{item->content, line.size()};
  return {};
}

bool stable(const Document& doc, std::size_t row, BlockKind kind,
            Text line, std::size_t begin, std::size_t end) {
  if (kind == heading) {
    const auto title = heading_parts(line);
    return title.begin == begin && title.end == end;
  }
  if (kind == list || kind == quote) {
    // A deeply indented list item is first considered as a table
    // header. The delimiter below it can itself be part of this edit.
    if (kind == list && line.starts_with("    ") &&
        table_columns(line) != table_columns(doc.line(row))) return false;
    const auto item = block_prefix(line, kind);
    return item && item->content == begin;
  }
  if (kind == paragraph && line.find_first_not_of(" \t") == Text::npos) {
    const auto start = doc.line_start(row);
    return !line.empty() || !start || doc.source()[start - 1] != '\r' ||
           !doc.source().substr(start + doc.line(row).size()).starts_with('\n');
  }
  if (!paragraph_line(line) || table_columns(line) != table_columns(doc.line(row)))
    return false;
  // Formatting a borderless header can expose a delimiter row and turn
  // the preceding paragraph into the new header. Body rows are already
  // consumed by this table and cannot promote a preceding line.
  if (kind == table) {
    const auto at = doc.line_start(row);
    return doc.block_at(at)->begin != at || !promotes_previous_row(doc, row, line);
  }
  if (row && nested_marker(line) && doc.block_at(doc.line_start(row) - 1)->kind == list) return false;
  return !promotes_previous_row(doc, row, line);
}
} // namespace

bool nested_marker(Text line) {
  if (!line.starts_with("    ")) return false;
  const auto at = line.find_first_not_of(' ');
  return at != Text::npos && list_marker(line.substr(at)).has_value();
}

std::optional<InlineScope> inline_scope(const Document& doc, std::size_t row,
                                         std::size_t position, bool multiline) {
  const auto start = doc.line_start(row);
  const auto line = doc.line(row);
  if (line.size() > inline_line_limit) return {};
  const auto block = doc.block_at(start);
  if (!block && in_open_fence(doc)) return {};
  const auto kind = block ? block->kind : blank;
  if (multiline && kind == table) return {};
  const auto window = fragment(doc, row, kind, position);
  if (!window) return {};
  const auto [begin, end] = *window;
  return InlineScope{row, kind, begin, line.substr(begin, end - begin)};
}

bool InlineScope::accepts(const Document& doc, const InlineChange& change) const {
  const auto line = doc.line(row);
  if (line.size() - body.size() + change.text.size() > inline_line_limit) return false;
  std::string candidate(line.substr(0, offset));
  candidate.append(change.text).append(line.substr(offset + body.size()));
  auto end = offset + change.text.size();
  // A typed trailing space is hidden until the next character. Exclude
  // only padding here, not an exposed closing hash or an opening prefix.
  if (kind == heading && change.right == change.text.size() && change.left < change.right)
    end = offset + (change.text.find_last_not_of(" \t") + 1);
  return stable(doc, row, kind, candidate, offset, end) &&
         valid_table_field(candidate, {offset + change.left, offset + change.right});
}

} // namespace cgpui::markdown::detail
