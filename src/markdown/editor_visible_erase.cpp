#include "editor_visible_internal.hpp"
#include "inline_delimiters_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {
using Text = std::string_view;

std::optional<InlineChange> VisibleText::rewrite(LineWindow range, LineWindow selection, Text insert) const {
  if (range.begin > range.end || range.end > bytes.size() ||
      !std::ranges::binary_search(stops, range.begin) || !std::ranges::binary_search(stops, range.end))
    return {};
  if (range.begin == range.end) {
    if (selection.begin != selection.end || insert.empty()) return {};
    const auto at = selection.begin;
    InlineChange change{std::string(source), at, at + insert.size()};
    change.text.insert(at, insert);
    if (!preserves(range, change)) {
      const auto pair = placeholder(at);
      if (!pair || !preserves(*pair, change)) return {};
    }
    return change;
  }
  // Map the visible interval to a set of source cuts. Delimiters can lie
  // outside either endpoint, including the entire destination of a link.
  std::vector<bool> cut(source.size());
  for (auto i = range.begin; i < range.end; ++i) cut[start(i)] = cut[bytes[i]] = true;
  const auto remove = [&](std::size_t first, std::size_t last) {
    const auto a = display(first), b = display(last);
    if (a < range.begin || b > range.end) return false;
    // Typing over just the label keeps its wrappers. A wider gesture
    // covering a complete atom removes it along with its hidden syntax.
    return insert.empty() || a != range.begin || b != range.end ||
           (selection.begin <= first && last <= selection.end);
  };
  for (std::size_t i = 0; i < source.size(); ++i) {
    const auto close = mates[i];
    if (!Text("*_~").contains(source[i]) || close == Text::npos || close <= i) continue;
    if (remove(i, close + 1)) cut[i] = cut[close] = true;
  }
  std::size_t url = 0;
  for (const auto& span : spans) {
    if (span.code) {
      const auto ticks = inline_run(source, span.end);
      if (remove(span.begin - ticks, span.end + ticks))
        std::fill(cut.begin() + span.begin - ticks, cut.begin() + span.end + ticks, true);
    }
    if (span.url_begin && span.url_begin != url) {
      url = span.url_begin;
      if (remove(span.label_begin - 1 - span.image, span.url_end + 1))
        std::fill(cut.begin() + span.label_begin - 1 - span.image, cut.begin() + span.url_end + 1, true);
    }
  }
  const auto seam = static_cast<std::size_t>(std::find(cut.begin(), cut.end(), true) - cut.begin());
  InlineChange result{std::string(source.substr(0, seam)), seam, seam + insert.size()};
  result.text.reserve(source.size() + insert.size());
  result.text.append(insert);
  for (std::size_t i = seam; i < source.size(); ++i)
    if (!cut[i]) result.text += source[i];
  if (!preserves(range, result)) return {};
  return result;
}

// A line break cannot be inside any surviving wrapper. At an ambiguous
// visual stop, close all runs on the left before opening any on the right.
std::optional<std::size_t> VisibleText::split(std::size_t raw) const {
  const auto at = display(raw);
  if (!std::ranges::binary_search(stops, at)) return {};
  auto seam = at ? bytes[at - 1] + 1 : 0;
  const auto pair = [&](std::size_t begin, std::size_t end) {
    if (display(begin) >= at) return true;
    if (display(end) > at) return false;
    seam = std::max(seam, end);
    return true;
  };
  for (std::size_t i = 0; i < source.size(); ++i)
    if (Text("*_~").contains(source[i]) && mates[i] != Text::npos && mates[i] > i &&
        !pair(i, mates[i] + 1)) return {};
  for (const auto& span : spans) {
    if (span.code && !pair(span.begin, span.end + inline_run(source, span.end))) return {};
    if (span.url_begin && !pair(span.label_begin - 1 - span.image, span.url_end + 1)) return {};
  }
  return seam;
}

} // namespace cgpui::markdown::detail
