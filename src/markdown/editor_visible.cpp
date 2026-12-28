#include "editor_internal.hpp"
#include "editor_visible_internal.hpp"
#include "editor_visible_lines_internal.hpp"
#include "table_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {
using detail::InlineScope;
using detail::VisibleText;

std::size_t local(std::size_t pos, std::size_t base) {
  return pos < base ? 0 : pos - base;
}

bool plain(InlineScope scope) {
  return scope.kind == BlockKind::blank ||
         (scope.kind == BlockKind::paragraph && scope.body.find_first_of("\\[`*_~") == std::string_view::npos);
}

// Move to the facing side of a neighbouring field, without making the
// pipe or the alignment row editable text.
std::optional<std::size_t> neighbour(const Document& doc, std::size_t row, std::size_t pos, int dir) {
  const auto cell = detail::cell_at(doc, pos);
  if (!cell || (dir < 0 && !cell->column)) return {};
  const auto column = dir < 0 ? cell->column - 1 : cell->column + 1;
  const auto line = doc.line(row);
  const auto field = detail::table_field(line, column);
  if (!field) return {};
  const auto [a, b] = field->content(line);
  return doc.line_start(row) + (dir < 0 ? b : a);
}
} // namespace

bool Editor::move_visible(int direction, bool extend) {
  if (direction != -1 && direction != 1) return false;
  if (table_range() || (!extend && anchor() != head())) return move(direction, extend);
  const auto& doc = document();
  const auto row = doc.line_at(head());
  const auto go = [&](std::size_t at) { return at != head() && select(extend ? anchor() : at, at); };
  const auto cross = [&] {
    auto next = row;
    do {
      if (direction < 0 ? !next : next + 1 >= doc.line_count()) return false;
      if (direction < 0) --next;
      else ++next;
    } while (detail::visible_rule(doc, next));
    return go(doc.line_start(next) + (direction < 0 ? doc.line(next).size() : 0));
  };
  if (detail::visible_rule(doc, row)) return cross();
  const auto scope = detail::visible_scope(doc, row, head());
  if (!scope || plain(*scope)) return move(direction, extend);
  const auto begin = doc.line_start(row);
  const auto base = begin + scope->offset;
  const VisibleText view(scope->body);
  const auto step = view.adjacent(view.display(local(head(), base)), direction);
  if (step) {
    const auto at = direction < 0 ? step->begin : step->end;
    // Opposite sides of invisible syntax can represent the same stop.
    // Undoing a Shift gesture must not leave a hidden source selection.
    if (extend && anchor() != head() && anchor() >= base && anchor() <= base + scope->body.size() &&
        view.display(anchor() - base) == at) return go(anchor());
    return go(base + (direction < 0 ? view.start(at) : view.bytes[at - 1] + 1));
  }
  if (scope->kind == BlockKind::table)
    if (const auto next = neighbour(doc, row, head(), direction)) return go(*next);
  return cross();
}

bool Editor::erase_visible(int direction) {
  if ((direction != -1 && direction != 1) || table_range()) return false;
  if (anchor() != head()) return replace_visible({});
  const auto& doc = document();
  const auto row = doc.line_at(head());
  if (detail::visible_rule(doc, row)) return false;
  const auto scope = detail::visible_scope(doc, row, head());
  const auto raw = [&] { return direction < 0 ? backspace() : erase_forward(); };
  if (!scope || plain(*scope)) return raw();
  const auto base = doc.line_start(row) + scope->offset;
  const VisibleText view(scope->body);
  const auto range = view.adjacent(view.display(local(head(), base)), direction);
  if (!range) {
    if (scope->kind == BlockKind::table) return false;
    const auto edge = doc.line_start(row) + (direction > 0 ? doc.line(row).size() : 0);
    return head() == edge && raw();
  }
  const auto change = view.rewrite(*range, {}, {});
  if (!change || !scope->accepts(doc, *change)) return false;
  const auto caret = base + change->left;
  return state_->commit(base, base + scope->body.size(), change->text, {caret, caret});
}

bool Editor::replace_visible(std::string_view utf8) {
  if (table_range()) return false;
  const auto& doc = document();
  const auto [a, b] = std::minmax({anchor(), head()});
  const auto row = doc.line_at(a);
  if (row != doc.line_at(b)) {
    if (detail::safe_edges(doc, a, b)) return replace(utf8);
    const auto start = doc.line_start(row);
    const auto last = doc.line_at(b);
    const auto end = doc.line_start(last) + doc.line(last).size();
    if (end - start > State::batch_bytes) return false;
    const auto result = detail::merge_selection(doc, a, b, utf8);
    if (!result) return false;
    const auto after = start + result->caret;
    return state_->commit(start, end, result->line, {after, after});
  }
  if (detail::visible_rule(doc, row)) return false;
  auto scope = detail::visible_scope(doc, row, a);
  if (!scope || plain(*scope)) return replace(utf8);
  const auto base = doc.line_start(row) + scope->offset;
  // A trailing space in a title or cell is temporarily padding. The next
  // character makes it internal again. Never extend into a pipe or hashes.
  if (a == b && a > base + scope->body.size()) {
    const auto gap = doc.source().substr(base + scope->body.size(), a - base - scope->body.size());
    if (gap.find_first_not_of(" \t") == gap.npos) scope->body = doc.source().substr(base, a - base);
  }
  const auto end = base + scope->body.size();
  if (a < base || b > end)
    return scope->kind != BlockKind::table && a == doc.line_start(row) &&
           b == a + doc.line(row).size() && replace(utf8);
  if (utf8.size() > detail::inline_line_limit || utf8.find_first_of("\r\n") != utf8.npos ||
      !cgpui::utf8::valid(utf8)) return false;
  const VisibleText view(scope->body);
  const detail::LineWindow range{view.display(a - base), view.display(b - base)};
  auto change = view.rewrite(range, {a - base, b - base}, utf8);
  // A space just inside a closing ** would invalidate the whole pair.
  // Try the outside of the same visible stop, not an unrelated raw offset.
  if (!change && a == b && !utf8.empty() && (utf8.front() == ' ' || utf8.front() == '\t') &&
      range.begin && view.bytes[range.begin - 1] + 1 == a - base) {
    const auto split = view.split(a - base);
    if (split && *split != a - base) change = view.rewrite(range, {*split, *split}, utf8);
  }
  if (!change || !scope->accepts(doc, *change)) return false;
  const auto caret = base + change->right;
  return state_->commit(base, end, change->text, {caret, caret});
}

} // namespace cgpui::markdown
