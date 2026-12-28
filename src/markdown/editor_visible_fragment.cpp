#include "editor_visible_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown::detail {
using Text = std::string_view;

// A syntactically valid result is not enough: punctuation at the seam
// could become live Markdown, swallow a neighbour or retarget a label.
bool VisibleText::preserves(LineWindow range, const InlineChange& edit, LineWindow gap) const {
  const Text fresh = edit.text;
  const auto parsed = parse_inline(fresh);
  auto next = parsed.begin();
  auto at = parsed.empty() ? 0 : next->begin;
  std::size_t prev_url = 0, url = 0, visible = 0;
  const auto advance = [&] {
    if (++at == next->end && ++next != parsed.end()) at = next->begin;
  };
  // Every inserted byte must actually be visible. In particular, typing
  // a bracket over a partial label must not silently rewrite its URL.
  const auto inserted = [&] {
    for (auto i = edit.left; i < edit.right; ++i) {
      if (next == parsed.end() || at != i) return false;
      advance();
    }
    return true;
  };
  for (const auto& run : spans) {
    for (auto i = run.begin; i < run.end; ++i, ++visible) {
      if (visible == range.begin && !inserted()) return false;
      if (range.begin <= visible && visible < range.end) continue;
      if (next == parsed.end() || source[i] != fresh[at] ||
          (visible < range.begin) != (at < edit.left) ||
          run.link != next->link || run.image != next->image || run.code != next->code ||
          ((visible < gap.begin || visible >= gap.end) &&
           (run.bold != next->bold || run.italic != next->italic || run.strike != next->strike))) return false;
      // A URL is compared once per surviving label, not once per byte.
      if ((run.url_begin != prev_url) != (next->url_begin != url)) return false;
      if (run.url_begin != prev_url) {
        prev_url = run.url_begin;
        url = next->url_begin;
        if (source.substr(prev_url, run.url_end - prev_url) !=
            fresh.substr(url, next->url_end - url)) return false;
      }
      advance();
    }
  }
  if (visible == range.begin && !inserted()) return false;
  return next == parsed.end();
}

// Keep one side of a visual stop, not merely the bytes to its left or
// right. Deleting the opposite side retains precisely the still-needed
// delimiter pairs, code ticks and complete link destinations.
std::optional<std::string> VisibleText::portion(std::size_t stop, bool left) const {
  if (!stop || stop >= text.size() || !std::ranges::binary_search(stops, stop)) return {};
  const auto cut = [&](std::size_t at) {
    return left ? LineWindow{at, text.size()} : LineWindow{0, at};
  };
  if (auto half = rewrite(cut(stop), {}, {})) return std::move(half->text);

  // "**sea level**" cannot close on a space. Peel just the edge spaces
  // and put them outside emphasis, but never out of their link or code.
  LineWindow gap{stop, stop};
  if (left) {
    while (gap.begin && Text(" \t").contains(text[gap.begin - 1])) --gap.begin;
  } else {
    while (gap.end < text.size() && Text(" \t").contains(text[gap.end])) ++gap.end;
  }
  if (gap.begin == gap.end) return {};
  auto trimmed = rewrite(cut(left ? gap.begin : gap.end), {}, {});
  if (!trimmed) return {};
  const auto spaces = Text(text).substr(gap.begin, gap.end - gap.begin);
  const auto try_gap = [&](std::size_t at) {
    auto& half = *trimmed;
    half.text.insert(at, spaces);
    half.left = half.right = left ? half.text.size() : 0;
    if (preserves(cut(stop), half, gap)) return true;
    half.text.erase(at, spaces.size());
    return false;
  };
  if (try_gap(left ? trimmed->text.size() : 0)) return std::move(trimmed->text);
  const auto runs = parse_inline(trimmed->text);
  if (runs.empty()) return {};
  const auto& edge = left ? runs.back() : runs.front();
  if (!edge.link || !try_gap(left ? edge.url_begin - 2 : edge.label_begin)) return {};
  return std::move(trimmed->text);
}

} // namespace cgpui::markdown::detail
