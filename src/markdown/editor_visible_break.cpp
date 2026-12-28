#include "editor_internal.hpp"
#include "editor_visible_internal.hpp"
#include "editor_visible_lines_internal.hpp"
#include "block_prefix_internal.hpp"
#include "document_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown {
namespace {
using Text = std::string_view;
using detail::BrokenLines;
using detail::InlineScope;
using detail::LineWindow;
using detail::VisibleText;
using enum BlockKind;

enum class CutMode { plain_selection, seam, reopen };

std::optional<BrokenLines> partition(const Document& doc, InlineScope scope,
                                     const VisibleText& view, LineWindow cut, CutMode mode) {
  // Splitting a label can clone its destination. An image, in contrast,
  // is a single object: do not turn one illustration into two.
  for (const auto& run : view.spans)
    if (run.image && view.display(run.label_begin) < cut.begin &&
        cut.end < view.display(run.url_begin - 2)) return {};
  auto left = cut.begin ? view.portion(cut.begin, true) : std::optional<std::string>("");
  auto right = cut.end < view.text.size() ? view.portion(cut.end, false) : std::optional<std::string>("");
  if (!left || !right) return {};

  const auto kind = scope.kind == heading || mode == CutMode::plain_selection ? paragraph : scope.kind;
  std::string marker;
  const auto line = doc.line(scope.row);
  if (const auto prefix = detail::block_prefix(line, kind)) {
    auto next = detail::next_marker(line, *prefix);
    if (!next) return {};
    marker = std::move(*next);
  }
  return detail::join_lines(doc, detail::retained_line(doc, scope, *left),
                            {scope.row, kind, marker, *right, {}}, mode == CutMode::reopen);
}
} // namespace

bool Editor::break_visible() {
  if (table_range()) return false;
  const auto& doc = document();
  const auto [a, b] = std::minmax({anchor(), head()});
  const auto row = doc.line_at(a);
  const auto start = doc.line_start(row);
  if (row == doc.line_at(b)) {
    const auto scope = detail::visible_scope(doc, row, a);
    if (scope && scope->kind != table && a >= start + scope->offset &&
        b <= start + scope->offset + scope->body.size() &&
        (scope->kind == heading || scope->body.find_first_of("\\[`*_~") != Text::npos)) {
      const VisibleText view(scope->body);
      const auto base = start + scope->offset;
      const LineWindow cut{view.display(a - base), view.display(b - base)};
      if (a != b && cut.begin == cut.end) return false;
      const bool whole = a == start && b == start + doc.line(row).size();
      if (a == b ? cut.begin && cut.end < view.text.size() : !whole) {
        const auto seam = view.split(a - base);
        auto mode = a == b && seam ? CutMode::seam : CutMode::reopen;
        // A plain selection outside all wrappers must not start a new
        // list item just because a later word is styled. Still validate
        // both fragments so the cut cannot expose e.g. a code fence.
        if (a != b && b - a == cut.end - cut.begin && seam == a - base && view.split(b - base) == b - base)
          mode = CutMode::plain_selection;
        const auto result = partition(doc, *scope, view, cut, mode);
        if (!result) return false;
        const auto after = start + result->caret;
        return state_->commit(start, start + doc.line(row).size(), result->line, {after, after});
      }
    }
  }
  auto at = a;
  if (a == b) {
    const auto seam = detail::visible_break(doc, a);
    if (!seam) return false;
    at = *seam;
    if (continue_at(at)) return true;
  } else if (!detail::safe_edges(doc, a, b)) {
    // A cut through formatting on different rows needs two independent
    // wrappers. Both existing blocks keep their own structural markers.
    const auto last = doc.line_at(b);
    const auto end = doc.line_start(last) + doc.line(last).size();
    if (row == last || end - start > State::batch_bytes) return false;
    const auto result = detail::break_selection(doc, a, b);
    if (!result) return false;
    const auto after = start + result->caret;
    return state_->commit(start, end, result->line, {after, after});
  }
  const auto ending = detail::line_ending(doc, row);
  const auto end = a == b ? at : b;
  if ((ending == "\n" && at && doc.source()[at - 1] == '\r') ||
      (ending == "\r" && doc.source().substr(end).starts_with('\n'))) return false;
  const auto after = at + ending.size();
  return state_->commit(at, end, ending, {after, after});
}

} // namespace cgpui::markdown
