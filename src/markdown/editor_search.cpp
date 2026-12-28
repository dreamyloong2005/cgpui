#include "editor_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {

bool search(Editor& editor, std::string_view needle, bool previous) {
  const auto source = editor.document().source();
  const auto n = needle.size();
  if (!n || n > source.size()) return false;

  // Partition candidate starts, not source substrings: a single occurrence
  // straddling the current caret must still be reachable after wrapping.
  const auto scan = [&](std::size_t first, std::size_t stop) {
    while (first < stop) {
      const auto pos = previous ? source.rfind(needle, stop - 1) : source.find(needle, first);
      if (pos < first || pos >= stop) break;
      if (editor.select(pos, pos + n)) return true;
      // An invalid cluster boundary does not exclude overlapping starts.
      if (previous) stop = pos;
      else first = pos + 1;
    }
    return false;
  };
  if (previous) {
    const auto left = std::min(editor.anchor(), editor.head());
    const auto stop = left < n ? 0 : left - n + 1;
    return scan(0, stop) || scan(stop, source.size());
  }
  const auto right = std::max(editor.anchor(), editor.head());
  return scan(right, source.size()) || scan(0, right);
}

} // namespace

bool Editor::find(std::string_view needle) { return search(*this, needle, false); }
bool Editor::find_previous(std::string_view needle) { return search(*this, needle, true); }

bool Editor::replace_match(std::string_view needle, std::string_view replacement) {
  const auto left = std::min(anchor(), head()), right = std::max(anchor(), head());
  return !needle.empty() && document().source().substr(left, right - left) == needle &&
         replace(replacement);
}

std::size_t Editor::replace_all(std::string_view needle, std::string_view replacement) {
  constexpr auto limit = State::batch_bytes;
  const auto source = document().source();
  if (needle.empty() || needle.size() > std::min(limit, source.size()) || replacement.size() > limit ||
      needle == replacement) return 0;

  // Both arguments may borrow the source. Scan it without mutating the
  // selection or storing a position per hit. Only commit once at the end.
  std::size_t first = 0, end = 0, count = 0;
  std::string rebuilt;
  for (auto pos = source.find(needle); pos != std::string_view::npos;) {
    const auto next = pos + needle.size();
    // snap reuses the editor's per-line grapheme index. Since the document
    // is valid UTF-8, matching whole graphemes also validates the needle.
    if ((pos != end && state_->snap(pos) != pos) || state_->snap(next) != next) {
      pos = source.find(needle, pos + 1);
      continue;
    }
    if (!count) first = end = pos;
    // The inverse splice retains the old bytes, even for a deletion.
    if (next - first > limit) return 0;
    const auto gap = pos - end;
    const auto remaining = limit - rebuilt.size();
    if (gap > remaining || replacement.size() > remaining - gap) return 0;
    rebuilt.append(source.substr(end, gap)).append(replacement);
    end = next;
    ++count;
    pos = source.find(needle, end);
  }
  if (!count) return 0;
  const auto caret = first + rebuilt.size();
  // commit delegates UTF-8 validation to Document and snaps a caret at a
  // newly joined cluster. Rejection leaves selection and redo untouched.
  return state_->commit(first, end, rebuilt, {caret, caret}) ? count : 0;
}

} // namespace cgpui::markdown
