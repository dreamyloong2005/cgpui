#include "editor_visible_lines_internal.hpp"
#include "editor_visible_internal.hpp"
#include "table_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown::detail {
namespace {
using Text = std::string_view;
using Runs = std::vector<InlineSpan>;

// Deleting between **a** and **b** must not leave four literal stars.
// Fold only complete, mirrored, hidden wrappers. Never splice URL bytes.
std::size_t shared_markers(Text left, const Runs& lhs, Text right, const Runs& rhs) {
  if (lhs.empty() || rhs.empty()) return 0;
  const auto close = left.substr(lhs.back().end);
  const auto open = right.substr(0, rhs.front().begin);
  if (close.empty() || close.size() > left.size() / 2 || close.size() != open.size() ||
      close.find_first_not_of("*_~`") != Text::npos) return 0;
  return std::equal(close.begin(), close.end(), open.rbegin()) ? close.size() : 0;
}

// The retained fragments were checked separately. Parsing them together
// can still join delimiter runs, turn a link into an image or swallow
// inserted punctuation. Compare both the raw intervals and their roles.
bool same_runs(const VisibleText& joined, Runs expected, const Runs& right,
               std::size_t seam, std::size_t added, std::size_t fold) {
  const auto append = [&](InlineSpan run, std::size_t base) {
    run.begin += base;
    run.end += base;
    if (run.url_begin) {
      run.label_begin += base;
      run.url_begin += base;
      run.url_end += base;
    }
    // Adjacent text with the same style can be emitted as a single run.
    if (!expected.empty() && expected.back().end == run.begin) {
      auto previous = expected.back();
      previous.begin = run.begin;
      previous.end = run.end;
      if (previous == run) {
        expected.back().end = run.end;
        return;
      }
    }
    expected.push_back(run);
  };
  if (added) append({.end = added}, seam);
  for (auto run : right) append(run, seam + added - fold);
  return expected == joined.spans;
}
} // namespace

std::optional<BrokenLines> merge_selection(const Document& doc, std::size_t a, std::size_t b,
                                           Text insert) {
  if (insert.size() > line_budget || insert.find_first_of("\r\n") != Text::npos ||
      !utf8::valid(insert)) return {};
  const auto pair = retain_selection(doc, a, b);
  if (!pair) return {};
  const auto& [first, last, left, right] = *pair;
  // A raw selection of invisible wrappers and just one line ending
  // is not a visible range. Ordinary raw seams are handled by the caller.
  if (last.row == first.row + 1 && left == first.body && right == last.body) return {};

  auto lhs = parse_inline(left);
  const auto rhs = parse_inline(right);
  const auto fold = insert.empty() ? shared_markers(left, lhs, right, rhs) : 0;
  const auto seam = left.size() - fold;
  std::string body(left, 0, seam);
  body.append(insert).append(right, fold);
  const auto part = retained_line(doc, first, body);
  if (part.prefix.size() + body.size() + part.suffix.size() > line_budget) return {};
  std::string line(part.prefix);
  line.append(body).append(part.suffix);
  if (!merged_shape(doc, part, last, line)) return {};
  const auto begin = part.prefix.size() + seam, caret = begin + insert.size();
  if (!valid_table_field(line, {begin, caret})) return {};
  const VisibleText joined(body);
  if (!same_runs(joined, std::move(lhs), rhs, seam, insert.size(), fold)) return {};
  // Grapheme boundaries in the raw line and the rendered text can
  // disagree, e.g. a combining mark immediately after a closing **.
  for (auto pos : {seam, seam + insert.size()})
    if (!std::ranges::binary_search(joined.stops, joined.display(pos))) return {};
  return BrokenLines{std::move(line), caret};
}

} // namespace cgpui::markdown::detail
