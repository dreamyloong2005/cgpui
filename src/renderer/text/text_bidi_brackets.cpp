#include "text_bidi_brackets_internal.hpp"
#include "../../core/text_direction_controls_internal.hpp"
#include "text_bracket_data_internal.hpp"
#include "text_shaping_native_internal.hpp"

#include <algorithm>
#include <array>

namespace cgpui::detail {
namespace {
using C = BidiClass;

std::uint32_t symbol(char32_t cp) {
  if (cp < '(' || cp > 0xffff) return 0;
  const auto it = std::ranges::lower_bound(text_bracket_data, cp << 16);
  return it != std::end(text_bracket_data) && (*it >> 16) == cp ? *it : 0;
}

struct Pair {
  std::size_t open, close;
};

// BD16 compares closing brackets by canonical equivalence, not by
// compatibility or glyph appearance. These are the only two equivalents.
char32_t canonical_close(char32_t cp) {
  return cp == 0x232a ? 0x3009 : cp;
}

// Record slots at opening time so outer pairs are processed first, even
// though they close last. A discarded or unmatched opening has no close.
std::vector<Pair> match(std::string_view text, BidiColumns columns,
                        std::span<const C> types) {
  struct Pending { char32_t expected; std::size_t slot; };
  std::array<Pending, 63> stack;
  std::size_t depth = 0;
  std::vector<Pair> pairs;
  for (std::size_t i = 0; i < types.size(); ++i) {
    if (types[i] != C::on) continue;
    const auto cp = columns.base(text, i);
    const auto word = symbol(cp);
    const auto kind = (word >> 13) & 3;
    if (kind == 1) {
      if (depth == stack.size()) return {}; // BD16: discard even previously completed pairs.
      const auto close = static_cast<char32_t>(cp + (word & 8191) - 4096);
      stack[depth++] = {canonical_close(close), pairs.size()};
      pairs.push_back({i, 0});
    } else if (kind == 2) {
      for (auto j = depth; j > 0; --j) {
        if (stack[j - 1].expected != canonical_close(cp)) continue;
        depth = j - 1;
        pairs[stack[depth].slot].close = i;
        break;
      }
    }
  }
  return pairs;
}

C strong(C t) {
  return t == C::an || t == C::en ? C::r : t;
}
} // namespace

bool needs_bidi_shaping(std::string_view text) {
  for (std::size_t at = 0, length = 0; at < text.size(); at += length) {
    const auto cp = text_shaping_decode_utf8(text, at, &length);
    if (text_direction_control(cp) || symbol(cp)) return true;
  }
  return false;
}

void resolve_bidi_brackets(std::string_view text, BidiColumns columns,
                           std::span<C> types, C base, C sos) {
  auto before = sos;
  std::size_t cursor = 0;
  for (const auto& [open, close] : match(text, columns, types)) {
    if (!close) continue;
    // N0: the embedding direction wins anywhere inside the pair. If
    // only the opposite occurs, inherit the preceding strong direction.
    // The bounded stack limits visits to any interior column to 63.
    auto inside = C::on;
    for (auto i = open + 1; i < close; ++i) {
      if (types[i] == C::on) continue;
      inside = strong(types[i]);
      if (inside == base) break;
    }
    if (inside == C::on) continue;
    for (; cursor < open; ++cursor) {
      if (types[cursor] != C::on) before = strong(types[cursor]);
    }
    // N0 also changes following original NSMs (after X9 removal).
    for (auto i : {open, close}) {
      types[i] = inside == base ? base : before;
      for (auto j = i + 1; j < types.size() && types[j] == C::on &&
           bidi_class(columns.base(text, j)) == C::nsm; ++j)
        types[j] = types[i];
    }
  }
}

} // namespace cgpui::detail
