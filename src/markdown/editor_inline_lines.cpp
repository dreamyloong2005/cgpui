#include "editor_internal.hpp"
#include "editor_inline_scope_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {
using Text = std::string_view;

// Clip to the selected part of the body before trimming. Indentation,
// hard breaks and blank rows stay in the gaps between replacements.
detail::LineWindow selected_text(Text body, std::size_t base, std::size_t left, std::size_t right) {
  auto lo = std::max(base, left) - base;
  auto hi = std::min(base + body.size(), right);
  if (hi <= base + lo) return {};
  hi -= base;
  while (lo < hi && Text(" \t").contains(body[lo])) ++lo;
  while (lo < hi && Text(" \t").contains(body[hi - 1])) --hi;
  return {lo, hi};
}
} // namespace

bool Editor::State::change_inline_lines(std::size_t left, std::size_t right, Text marker) {
  const auto first = document.line_at(left);
  const auto last = document.line_at(right - 1); // A trailing break never selects the next row.
  const auto begin = document.line_start(first);
  const auto end = std::max(right, document.line_start(last) + document.line(last).size());
  if (end - begin > batch_bytes) return false;
  const auto source = document.source();

  // Try enabling once, copying already styled fragments verbatim. Only
  // when every selected fragment was styled do we revisit them to remove
  // the style. Never retain a per-row parse tree or mutate during planning.
  for (bool enable_only : {true, false}) {
    std::string result;
    auto cursor = begin, new_left = left, new_right = right;
    bool found = false;
    for (auto row = first; row <= last; ++row) {
      const auto start = document.line_start(row);
      const auto scope = detail::inline_scope(document, row, start, true);
      if (!scope) return false;
      const auto base = start + scope->offset;
      const auto body = scope->body;
      const auto [lo, hi] = selected_text(body, base, left, right);
      if (lo == hi) continue;
      found = true;
      const auto change = detail::change_emphasis(body, lo, hi, marker, enable_only);
      if (!change) return false;
      if (change->text == body) continue;
      if (!scope->accepts(document, *change)) return false;
      const auto gap = base - cursor;
      if (gap > batch_bytes - result.size() ||
          change->text.size() > batch_bytes - result.size() - gap) return false;
      result.append(source.substr(cursor, gap));
      const auto origin = begin + result.size();
      result.append(change->text);
      cursor = base + body.size();

      // An endpoint on text follows it inside new markers. Endpoints in
      // a block prefix, suffix, untouched row or line break stay outside.
      if (left == base + lo) new_left = origin + change->left;
      new_right = right == base + hi ? origin + change->right
                                    : begin + result.size() + right - cursor;
      // Splitting or merging adjacent emphasis can move a delimiter
      // across selected padding. Keep that whitespace inside the range.
      const Text updated = change->text;
      if (base <= left && left < base + lo && !updated.starts_with(body.substr(0, lo))) {
        const auto n = base + lo - left;
        if (!updated.substr(0, change->left).ends_with(body.substr(lo - n, n))) return false;
        new_left = origin + change->left - n;
      }
      if (base + hi < right && right <= cursor && !updated.ends_with(body.substr(hi))) {
        const auto n = right - base - hi;
        if (!updated.substr(change->right).starts_with(body.substr(hi, n))) return false;
        new_right = origin + change->right + n;
      }
    }
    if (!found) return false;
    if (cursor == begin) continue;
    if (end - cursor > batch_bytes - result.size()) return false;
    const auto after = selection.anchor == left ? Selection{new_left, new_right} : Selection{new_right, new_left};
    return commit(begin, cursor, result, after);
  }
  return false;
}

} // namespace cgpui::markdown
