#include "editor_internal.hpp"
#include "block_prefix_internal.hpp"
#include "document_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {
using View = std::string_view;

// A local source splice, never an entire copy of the selected rows.
struct Change {
  std::size_t at, remove;
  View insert;
};

std::optional<Change> unquote(View line) {
  const auto at = line.find_first_not_of(" \t");
  if (at == View::npos || line[at] != '>') return {};
  auto next = at + 1;
  if (next < line.size() && (line[next] == ' ' || line[next] == '\t')) ++next;
  // Do not turn a quoted example into a fence consuming subsequent text.
  if (detail::opens_fence(line.substr(next))) return {};
  return Change{at, next - at, {}};
}

std::optional<Change> indent_item(const Document& doc, std::size_t start, View line,
                                  const detail::BlockPrefix& prefix, bool more) {
  const auto spaces = line.substr(prefix.indent, prefix.start - prefix.indent);
  if (spaces.contains('\t')) return {};
  if (!more) {
    if (spaces.empty()) return {};
    return Change{prefix.indent, std::min<std::size_t>(2, spaces.size()), {}};
  }
  // Four leading spaces only form a nested item after another list row.
  if (!prefix.indent && spaces.size() >= 2 &&
      (!start || doc.block_at(start - 1)->kind != BlockKind::list ||
       detail::table_header(doc, doc.line_at(start)))) return {};
  const auto compact = prefix.indent && line[prefix.indent - 1] == '>';
  return Change{prefix.indent, 0, compact ? "   " : "  "};
}
} // namespace

bool Editor::State::change_lines(LineEdit action) {
  constexpr auto limit = batch_bytes;
  if (selection.range) return false;
  const auto [left, right] = std::minmax(selection.anchor, selection.head);
  const auto first = document.line_at(left);
  const auto last = document.line_at(right - (right > left));
  const auto source = document.source();
  const auto change = [&](std::size_t start, View text) -> std::optional<Change> {
    const auto block = document.block_at(start);
    const auto kind = block ? block->kind : BlockKind::blank;
    if (kind == BlockKind::table || kind == BlockKind::fence ||
        (!block && detail::in_open_fence(document))) return {};
    if (action == LineEdit::quote) return Change{0, 0, "> "};
    if (action == LineEdit::unquote) return kind == BlockKind::quote ? unquote(text) : std::nullopt;
    const auto prefix = detail::block_prefix(text, kind);
    if (!prefix || !prefix->list) return {};
    if (action != LineEdit::task)
      return indent_item(document, start, text, *prefix, action == LineEdit::indent);
    if (!prefix->task) return {};
    const auto box = prefix->first_end + 1;
    return Change{box, 1, text[box] == ' ' ? "x" : " "};
  };

  auto after = selection;
  std::size_t begin = 0, end = 0;
  std::string result;
  for (auto row = first; row <= last; ++row) {
    const auto start = document.line_start(row);
    const auto text = document.line(row);
    const auto edit = change(start, text);
    if (!edit) return false;
    const auto at = start + edit->at;
    if (row == first) begin = end = at;
    if (edit->remove == text.size() && edit->insert.empty() && start &&
        source[start - 1] == '\r' && source.substr(at + edit->remove).starts_with('\n')) return false;
    const auto gap = at - end;
    if (gap > limit - result.size() || edit->insert.size() > limit - result.size() - gap ||
        at - begin > limit - edit->remove) return false;
    result.append(source.substr(end, gap)).append(edit->insert);
    end = at + edit->remove;
    // Endpoints follow the original text. Collapse positions inside a
    // removed prefix to its left edge. A task edit never moves offsets.
    const auto remap = [&](std::size_t old, std::size_t& current) {
      if (old >= at && action != LineEdit::task)
        current = begin + result.size() + (old > end ? old - end : 0);
    };
    remap(selection.anchor, after.anchor);
    remap(selection.head, after.head);
  }
  return commit(begin, end, result, after);
}

bool Editor::indent_list(int direction) {
  return (direction == 1 || direction == -1) &&
         state_->change_lines(direction > 0 ? State::LineEdit::indent : State::LineEdit::outdent);
}

bool Editor::quote_lines(int direction) {
  return (direction == 1 || direction == -1) &&
         state_->change_lines(direction > 0 ? State::LineEdit::quote : State::LineEdit::unquote);
}

bool Editor::toggle_task() { return state_->change_lines(State::LineEdit::task); }

} // namespace cgpui::markdown
