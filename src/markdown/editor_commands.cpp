#include "editor_internal.hpp"
#include "editor_inline_scope_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

bool Editor::toggle_marker(std::string_view marker) {
  if (marker != "*" && marker != "**" && marker != "_" && marker != "__" &&
      marker != "~~" && marker != "`") return false;
  const auto source = document().source();
  const auto left = std::min(anchor(), head());
  const auto right = std::max(anchor(), head());
  if (const auto range = table_range())
    return marker != "`" && state_->change_table_format(*range, marker);
  if (document().line_at(left) != document().line_at(right))
    return marker != "`" && state_->change_inline_lines(left, right, marker);
  const auto n = marker.size();
  const auto interior = [&](std::size_t begin, std::size_t size) {
    const auto end = begin + size;
    return anchor() <= head() ? State::Selection{begin, end} : State::Selection{end, begin};
  };
  if (marker != "`") {
    const auto& doc = document();
    const auto row = doc.line_at(left);
    const auto scope = detail::inline_scope(doc, row, left, false);
    if (!scope) return false;
    const auto base = doc.line_start(row) + scope->offset;
    const auto body = scope->body;
    if (left < base || right > base + body.size()) return false;
    const auto change = left == right ? detail::toggle_placeholder(body, left - base, marker)
                                     : detail::change_emphasis(body, left - base, right - base, marker);
    if (!change || !scope->accepts(doc, *change)) return false;
    return state_->commit(base, base + body.size(), change->text,
                          interior(base + change->left, change->right - change->left));
  }
  const auto selected = source.substr(left, right - left);
  if (source.substr(0, left).ends_with(marker) && source.substr(right).starts_with(marker)) {
    return state_->commit(left - n, right + n, selected, interior(left - n, selected.size()));
  }
  if (selected.size() >= 2 * n && selected.starts_with(marker) && selected.ends_with(marker)) {
    const auto content = selected.substr(n, selected.size() - 2 * n);
    return state_->commit(left, right, content, interior(left, content.size()));
  }
  std::string wrapped(marker);
  wrapped.append(selected).append(marker);
  return state_->commit(left, right, wrapped, interior(left + n, selected.size()));
}

} // namespace cgpui::markdown
