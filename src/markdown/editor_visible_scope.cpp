#include "editor_visible_internal.hpp"
#include "block_prefix_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {
// Only generated quote bars, bullets and checkboxes can make the
// preview longer than the source (even ![a](b) is at least [img] a).
bool expanded_preview(std::string_view line, InlineScope scope) {
  const auto prefix = block_prefix(line, scope.kind);
  if (!prefix) return false;
  auto width = std::size_t{4} * std::ranges::count(line.substr(0, prefix->start), '>');
  if (prefix->list) {
    width += prefix->start - prefix->indent;
    if (prefix->punctuation > prefix->start) width += prefix->first_end - prefix->start;
    else if (!prefix->task) width += 4;
    if (prefix->task) width += 4;
  } else {
    width = 4 * std::ranges::count(line.substr(0, prefix->content), '>');
  }
  if (width + scope.body.size() <= line_budget) return false;
  std::size_t last = 0;
  for (const auto& span : parse_inline(scope.body)) {
    if (span.image && last != span.url_begin) {
      last = span.url_begin;
      width += 6;
    }
    width += span.end - span.begin;
  }
  return width > line_budget;
}

bool visible_rule(const Document& doc, std::size_t row) {
  const auto table = table_location(doc, doc.line_start(row));
  return table && row == table->first + 1 && doc.line(row).size() <= line_budget;
}

// Match workspace_projection's literal fallback without a UI dependency.
// A cold keyboard event need not have any projected rows yet.
std::optional<InlineScope> visible_scope(const Document& doc, std::size_t row, std::size_t pos) {
  const auto line = doc.line(row);
  if (line.size() > line_budget) return {};
  const auto scope = inline_scope(doc, row, pos, false);
  if (!scope) return {};
  if (scope->kind == BlockKind::table) {
    const auto table = table_location(doc, pos);
    if (doc.line(table->first + 1).size() > line_budget) return {};
  } else if (expanded_preview(line, *scope)) return {};
  return scope;
}

std::optional<std::size_t> visible_break(const Document& doc, std::size_t pos) {
  const auto row = doc.line_at(pos);
  if (visible_rule(doc, row)) return {};
  const auto scope = visible_scope(doc, row, pos);
  if (!scope) return pos;
  if (scope->kind == BlockKind::table) return {};
  const auto start = doc.line_start(row);
  const auto base = start + scope->offset;
  if (pos == start || pos == start + doc.line(row).size()) return pos;
  if (pos < base || pos > base + scope->body.size()) return {};
  const auto at = VisibleText(scope->body).split(pos - base);
  if (!at || !valid_table_field(doc.line(row), {scope->offset + *at, scope->offset + *at})) return {};
  // At either visual edge move the break outside the whole title.
  // Its closing hashes must never appear as text on a new line.
  if (scope->kind == BlockKind::heading) {
    if (!*at) return start;
    if (*at == scope->body.size()) return start + doc.line(row).size();
  }
  return base + *at;
}

bool safe_edges(const Document& doc, std::size_t first, std::size_t last) {
  if (!first && last == doc.source().size()) return true;
  for (const auto pos : {first, last}) {
    const auto row = doc.line_at(pos);
    const auto base = doc.line_start(row);
    if (const auto table = table_location(doc, pos)) {
      // Only the outside of a table is a linear edit boundary.
      if ((row != table->first || pos != base) &&
          (row != table->last || pos != base + doc.line(row).size())) return false;
    } else if (pos != base && pos != base + doc.line(row).size() && visible_break(doc, pos) != pos)
      return false;
  }
  return true;
}

std::optional<std::string> copy_visible_selection(const Editor& editor) {
  const auto& doc = editor.document();
  const auto [a, b] = std::minmax({editor.anchor(), editor.head()});
  if (a == b || editor.table_range()) return {};
  const auto row = doc.line_at(a);
  if (row == doc.line_at(b)) {
    if (visible_rule(doc, row)) return {};
    if (const auto scope = visible_scope(doc, row, a)) {
      const auto base = doc.line_start(row) + scope->offset;
      if (a >= base && b <= base + scope->body.size()) {
        const VisibleText view(scope->body);
        const auto first = view.display(a - base), last = view.display(b - base);
        if (first == last || !std::ranges::binary_search(view.stops, first) ||
            !std::ranges::binary_search(view.stops, last)) return {};
        return view.text.substr(first, last - first);
      }
    }
  }
  // A whole block selection, a literal source window or a multi-line
  // gesture retains the raw Markdown clipboard contract.
  return std::string(doc.source().substr(a, b - a));
}

} // namespace cgpui::markdown::detail
