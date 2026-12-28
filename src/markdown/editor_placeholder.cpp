#include "editor_emphasis_internal.hpp"

namespace cgpui::markdown::detail {

std::optional<InlineChange> toggle_placeholder(std::string_view s, std::size_t at, std::string_view marker) {
  const auto n = marker.size();
  const bool remove = s.substr(0, at).ends_with(marker) && s.substr(at).starts_with(marker);
  const auto left = remove ? at - n : at;
  const auto right = remove ? at + n : at;
  // Never borrow part of a longer delimiter or split an escape.
  if ((left && s[left - 1] == marker.front()) ||
      (right < s.size() && s[right] == marker.front())) return {};
  std::size_t escapes = 0;
  while (escapes < left && s[left - escapes - 1] == '\\') ++escapes;
  if (escapes % 2) return {};

  // Verify both directions as deleting a literal empty pair. All its
  // bytes must be visible, and the rest of the projection must match.
  InlineChange plain{std::string(s), left, left};
  InlineChange marked{std::string(s), left + n, left + n};
  if (remove) plain.text.erase(left, 2 * n);
  else marked.text.insert(at, marker).insert(at, marker);
  const InlineTarget target{left, left + 2 * n, nullptr, false};
  if (!same_inline_content(marked.text, parse_inline(marked.text), target, plain)) return {};
  if (remove) return plain;
  return marked;
}
} // namespace cgpui::markdown::detail
