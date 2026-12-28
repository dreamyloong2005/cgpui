#include "editor_emphasis_internal.hpp"
#include "inline_delimiters_internal.hpp"

namespace cgpui::markdown::detail {
namespace {
using Text = std::string_view;

int region(std::size_t at, std::size_t left, std::size_t right) {
  return at < left ? -1 : at < right ? 0 : 1;
}
} // namespace

const InlineSpan* classify_emphasis(Text source, const std::vector<InlineSpan>& spans, InlineTarget& target) {
  const InlineSpan* first = nullptr;
  for (const auto& span : spans) {
    // Hidden bytes can be outside this span's visible text. Inspect both
    // endpoints even when only a later span intersects the selection.
    const auto inside = [&](std::size_t begin, std::size_t end) {
      return (begin < target.left && target.left < end) || (begin < target.right && target.right < end);
    };
    if (span.url_begin && inside(span.url_begin - 2, span.url_end + 1)) return nullptr;
    if (span.code) {
      const auto ticks = inline_run(source, span.end);
      if (inside(span.begin - ticks, span.end + ticks)) return nullptr;
    }
    if (span.end <= target.left || span.begin >= target.right) continue;
    if (!first) first = &span;
    if (!(span.*target.style)) target.enable = true;
  }
  return first;
}

// Compare the two projections in lockstep. This also rejects a marker
// becoming literal, a changed escape or a splice into a URL or code span.
bool same_inline_content(Text source, const std::vector<InlineSpan>& spans,
                         InlineTarget target, const InlineChange& change) {
  const auto fresh = parse_inline(change.text);
  auto next = fresh.begin();
  std::size_t at = next == fresh.end() ? 0 : next->begin;
  std::size_t previous = 0, current = 0;
  std::size_t skipped = 0;
  auto gap_start = target.left, gap_end = target.right;
  while (gap_start && Text(" \t").contains(source[gap_start - 1])) --gap_start;
  while (gap_end < source.size() && Text(" \t").contains(source[gap_end])) ++gap_end;
  for (const auto& old : spans) {
    for (auto i = old.begin; i < old.end; ++i) {
      if (!target.style && target.left <= i && i < target.right) {
        if (old.code) return false;
        ++skipped;
        continue;
      }
      if (next == fresh.end() || source[i] != change.text[at] ||
          old.link != next->link || old.image != next->image || old.code != next->code) return false;
      // A long destination shared by many styled pieces is compared once.
      if ((old.url_begin != previous) != (next->url_begin != current)) return false;
      if (old.url_begin != previous) {
        previous = old.url_begin;
        current = next->url_begin;
        if (source.substr(previous, old.url_end - previous) !=
            Text(change.text).substr(current, next->url_end - current)) return false;
      }
      const auto side = region(i, target.left, target.right);
      if (side != region(at, change.left, change.right)) return false;
      // Splitting "**one two**" after "one" moves the space outside
      // both runs. The space itself must survive, as must all other styles.
      auto expected = old;
      if (target.style && !side) expected.*target.style = target.enable;
      else if (target.style && i >= gap_start && i < gap_end) expected.*target.style = (*next).*target.style;
      if (expected.bold != next->bold || expected.italic != next->italic || expected.strike != next->strike)
        return false;
      if (++at == next->end && ++next != fresh.end()) at = next->begin;
    }
  }
  return next == fresh.end() && (target.style || skipped == target.right - target.left);
}
} // namespace cgpui::markdown::detail
