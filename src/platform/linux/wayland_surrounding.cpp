#include "wayland_surrounding_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>

namespace cgpui {

WaylandSurrounding wayland_surrounding(
    std::string_view text, std::size_t cursor, std::size_t anchor) {
  constexpr std::size_t limit = 4000;
  const auto [low, high] = std::minmax(cursor, anchor);
  const auto inside = [text](std::size_t offset) {
    return offset < text.size() && (static_cast<unsigned char>(text[offset]) & 0xc0) == 0x80;
  };
  // Never invent a shorter selection. Empty context also clears a previous
  // submission when the current selection cannot be represented on the wire.
  if (high > text.size() || high - low > limit || inside(low) || inside(high) ||
      text.substr(low, high - low).contains('\0')) return {};

  // Look only within reach of the selection. Do not join disjoint spans
  // around NULs: delete_surrounding_text counts bytes from the real caret.
  const auto spare = limit - (high - low);
  const auto before = std::min(low, spare);
  const auto left = text.substr(low - before, before);
  const auto right = text.substr(high, spare);
  const auto nul = left.rfind('\0');
  const auto available_left = nul == left.npos ? left.size() : left.size() - nul - 1;
  const auto available_right = std::min(right.find('\0'), right.size());
  const auto take_left = std::min(available_left, std::max(spare / 2, spare - available_right));
  auto begin = low - take_left;
  auto end = high + std::min(available_right, spare - take_left);
  while (begin < low && inside(begin)) ++begin;
  while (end > high && inside(end)) --end;
  const auto slice = text.substr(begin, end - begin);
  if (!utf8::valid(slice)) return {};
  return {std::string(slice), static_cast<std::int32_t>(cursor - begin),
          static_cast<std::int32_t>(anchor - begin)};
}

} // namespace cgpui
