#include "editor_emphasis_internal.hpp"
#include "inline_delimiters_internal.hpp"

namespace cgpui::markdown::detail {
namespace {
using Text = std::string_view;
using Positions = std::vector<std::size_t>;
using Style = bool InlineSpan::*;
constexpr Text symbols = "*_~";

bool carries(char c, std::size_t width, Style style) {
  if (style == &InlineSpan::strike) return c == '~';
  return c != '~' && (style == &InlineSpan::bold ? width >= 2 : width != 2);
}

// Remove only complete pairs of the requested style inside the selection.
// Other marker bytes (including the remaining part of a triple) stay intact.
std::string clear_pairs(Text s, const Positions& mates, InlineTarget target, std::size_t n) {
  std::vector<bool> skip(target.right - target.left);
  for (std::size_t i = 0; i < target.right;) {
    if (!symbols.contains(s[i]) || mates[i] == Text::npos) { ++i; continue; }
    const auto width = inline_width(s, mates, i);
    if (i >= target.left && mates[i] > i && mates[i] < target.right && carries(s[i], width, target.style)) {
      for (auto j = i + width - n; j < i + width; ++j)
        skip[j - target.left] = skip[mates[j] - target.left] = true;
    }
    i += width;
  }
  std::string result;
  for (auto i = target.left; i < target.right; ++i)
    if (!skip[i - target.left]) result += s[i];
  return result;
}

struct Layer { std::size_t begin, end; }; // Inside the matching pair.

std::optional<Layer> enclosing(Text s, const Positions& mates, InlineTarget target) {
  std::optional<Layer> layer;
  for (std::size_t i = 0; i < target.left;) {
    if (!symbols.contains(s[i]) || mates[i] == Text::npos) { ++i; continue; }
    const auto width = inline_width(s, mates, i);
    if (i + width <= target.left && mates[i] >= target.right + width - 1 && carries(s[i], width, target.style))
      layer = Layer{i + width, mates[i] + 1 - width};
    i += width;
  }
  return layer;
}

InlineChange split(Text s, const Positions& mates, Layer layer, InlineTarget& target,
                   std::size_t n, const InlineSpan& first) {
  const auto [a, b] = layer;
  auto lo = target.left, hi = target.right;
  // An outer layer can also surround other paired markers, e.g. ~~**x**~~.
  while (lo > a && hi < b) {
    if (symbols.contains(s[lo - 1]) && mates[lo - 1] == hi) { --lo; ++hi; }
    else if (first.url_begin && lo == first.label_begin && hi == first.url_begin - 2) {
      // Move the style boundary outside a complete link/image. The
      // returned selection still covers the label, never the address.
      lo = first.label_begin - 1 - first.image;
      hi = first.url_end + 1;
    } else break;
  }
  if (lo == a && hi == b) {
    std::string text(s.substr(0, a - n));
    text.append(s.substr(a, b - a)).append(s.substr(b + n));
    return {std::move(text), target.left - n, target.right - n};
  }
  // The verifier permits a change of emphasis only on the whitespace
  // adjacent to the complete atom, not on text outside the selection.
  const auto selection = target;
  target.left = lo;
  target.right = hi;
  while (lo > a && Text(" \t").contains(s[lo - 1])) --lo;
  while (hi < b && Text(" \t").contains(s[hi])) ++hi;
  const auto mark = s.substr(a - n, n);
  std::string text(s.substr(0, lo == a ? lo - n : lo));
  if (lo != a) text.append(mark);
  const auto left = text.size() + selection.left - lo;
  text.append(s.substr(lo, hi - lo));
  if (hi != b) text.append(mark);
  text.append(s.substr(hi == b ? hi + n : hi));
  return {std::move(text), left, left + selection.right - selection.left};
}

InlineChange wrap(Text s, const Positions& mates, InlineTarget target, Text mark, Text body, bool merge) {
  const auto n = mark.size();
  auto lo = target.left, hi = target.right;
  if (merge) {
    while (lo && Text(" \t").contains(s[lo - 1])) --lo;
    while (hi < s.size() && Text(" \t").contains(s[hi])) ++hi;
  }
  const bool join_left = merge && lo >= n && s.substr(lo - n, n) == mark && mates[lo - 1] < lo - 1;
  const bool join_right = merge && s.substr(hi, n) == mark && mates[hi] != Text::npos && mates[hi] > hi;
  std::string text(s.substr(0, join_left ? lo - n : target.left));
  text.append(join_left ? s.substr(lo, target.left - lo) : mark);
  const auto left = text.size();
  text.append(body);
  const auto right = text.size();
  text.append(join_right ? s.substr(target.right, hi - target.right) : mark);
  text.append(s.substr(join_right ? hi + n : target.right));
  return {std::move(text), left, right};
}
} // namespace

std::optional<InlineChange> change_emphasis(Text s, std::size_t left, std::size_t right, Text marker,
                                            bool enable_only) {
  const bool whole = !left && right == s.size();
  const auto mates = inline_mates(s);
  // A preview drag may start just inside a pair and end outside it (or
  // the reverse). Include only the hidden bytes paired with this range.
  while (left && symbols.contains(s[left - 1]) && mates[left - 1] >= left && mates[left - 1] < right) --left;
  while (right < s.size() && symbols.contains(s[right]) && mates[right] >= left && mates[right] < right) ++right;
  // A line edge can also include just the opener or closer of a longer span.
  while (left < right && symbols.contains(s[left]) && mates[left] != Text::npos && mates[left] >= right) ++left;
  while (left < right && symbols.contains(s[right - 1]) && mates[right - 1] < left) --right;
  if (left == right) return {};
  // After including hidden edge bytes, keep the caret inside all complete pairs.
  while (left < right && symbols.contains(s[left]) && mates[left] == right - 1) { ++left; --right; }
  const auto spans = inline_spans(s, mates);
  const Style style = marker == "~~" ? &InlineSpan::strike :
                      marker.size() == 2 ? &InlineSpan::bold : &InlineSpan::italic;
  InlineTarget target{left, right, style, false};
  const auto first = classify_emphasis(s, spans, target);
  if (!first) return {};
  if (!target.enable) {
    if (enable_only) return InlineChange{std::string(s), left, right};
    if (const auto layer = enclosing(s, mates, target)) {
      auto change = split(s, mates, *layer, target, marker.size(), *first);
      if (same_inline_content(s, spans, target, change)) return change;
      // With redundant layers (**__x__**), removing only one leaves
      // the style enabled. Clear all pairs only for a complete fragment.
      if (!whole) return {};
      target.left = left = 0;
      target.right = right = s.size();
    }
  }
  const auto body = clear_pairs(s, mates, target, marker.size());
  if (!target.enable) {
    InlineChange change{std::string(s.substr(0, left)), left, left + body.size()};
    change.text.append(body).append(s.substr(right));
    if (same_inline_content(s, spans, target, change)) return change;
    return {};
  }
  for (bool merge : {true, false}) {
    auto change = wrap(s, mates, target, marker, body, merge);
    if (same_inline_content(s, spans, target, change)) return change;
  }
  return {};
}
} // namespace cgpui::markdown::detail
