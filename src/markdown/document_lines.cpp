#include "cgpui/markdown/document.hpp"

#include <algorithm>

namespace cgpui::markdown {

std::size_t Document::line_count() const { return starts_.size() + 1; }

std::size_t Document::line_at(std::size_t byte) const {
  return static_cast<std::size_t>(std::ranges::upper_bound(starts_, byte) - starts_.begin());
}

std::size_t Document::line_start(std::size_t row) const {
  if (!row) return 0;
  return row < line_count() ? starts_[row - 1] : source_.size();
}

std::string_view Document::line(std::size_t row) const {
  if (row >= line_count()) return {};
  const auto start = line_start(row);
  const auto end = line_start(row + 1);
  auto text = source().substr(start, end - start);
  if (text.ends_with('\n')) text.remove_suffix(1);
  if (text.ends_with('\r')) text.remove_suffix(1);
  return text;
}

void Document::update_lines(std::size_t begin, std::size_t end, std::size_t after) {
  // A line starts after every LF and after any CR not followed by LF.
  // Only positions [begin, after] can change, including the two seams
  // where inserting or deleting one byte can split or merge a CRLF pair.
  const auto first = static_cast<std::size_t>(
      std::ranges::lower_bound(starts_, begin) - starts_.begin());
  const auto tail = line_at(end); // Old starts, before offsets are shifted.
  // Reuse the old slots, particularly for column edits and their inverses.
  // Only lines beyond the replaced count need temporary storage.
  auto next = first;
  std::vector<std::size_t> added;
  for (auto at = std::max<std::size_t>(begin, 1); at <= after; ++at) {
    const auto prev = source_[at - 1];
    if (prev == '\n' || (prev == '\r' && (at == source_.size() || source_[at] != '\n'))) {
      if (next < tail) starts_[next++] = at;
      else added.push_back(at);
    }
  }
  if (next < tail) starts_.erase(starts_.begin() + next, starts_.begin() + tail);
  if (!added.empty()) {
    starts_.insert(starts_.begin() + tail, added.begin(), added.end());
    next += added.size();
  }
  if (after != end) {
    for (auto& start : std::span(starts_).subspan(next)) start = after + (start - end);
  }
}

} // namespace cgpui::markdown
