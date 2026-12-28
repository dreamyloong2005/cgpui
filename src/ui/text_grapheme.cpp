#include "cgpui/ui/detail/text_grapheme.hpp"
#include "../core/text_breaks_internal.hpp"
#include "../core/text_direction_controls_internal.hpp"
#include "../core/text_marks_internal.hpp"
#include "../core/text_prepend_internal.hpp"

namespace cgpui::detail {

bool is_utf8_continuation(char value) {
  return (static_cast<unsigned char>(value) & 0xC0U) == 0x80U;
}

std::size_t next_codepoint_boundary(std::string_view text, std::size_t offset) {
  if (offset >= text.size()) return text.size();
  std::size_t next = offset + 1;
  while (next < text.size() && is_utf8_continuation(text[next])) ++next;
  return next;
}

namespace {
// The caller has checked the starting byte. Preserve TextModel's handling
// of malformed input: the actual continuation run determines the width.
std::uint32_t read(const std::string_view& text, std::size_t& at) {
  const auto first = static_cast<unsigned char>(text[at++]);
  const auto done = [&] { return at == text.size() || !is_utf8_continuation(text[at]); };
  if (first < 0x80U || done()) return first;
  // The three possible payload lengths are 11, 16 and 21 bits. Strip
  // the extra lead bit as soon as a longer run is established.
  const auto two = ((first & 0x1fU) << 6U) | (text[at++] & 0x3fU);
  if (done()) return two;
  const auto three = ((two & 0x3ffU) << 6U) | (text[at++] & 0x3fU);
  if (done()) return three;
  const auto four = ((three & 0x7fffU) << 6U) | (text[at++] & 0x3fU);
  if (done()) return four;
  do { ++at; } while (!done());
  return first;
}
} // namespace

GraphemeCodepoint decode_codepoint(std::string_view text, std::size_t offset) {
  if (offset >= text.size()) return {};
  const auto value = read(text, offset);
  return {.value = value, .next = offset};
}

bool is_combining_mark(std::uint32_t value) {
  return text_combining_mark(value);
}

bool is_variation_selector(std::uint32_t value) {
  return (value >= 0xFE00U && value <= 0xFE0FU) ||
         (value >= 0xE0100U && value <= 0xE01EFU);
}

bool is_regional_indicator(std::uint32_t value) {
  return value >= 0x1F1E6U && value <= 0x1F1FFU;
}

bool is_zero_width_joiner(std::uint32_t value) { return value == 0x200DU; }

bool can_restart_grapheme(std::string_view text, std::size_t offset) {
  if (!offset || offset == text.size()) return true;
  if (offset > text.size() || is_utf8_continuation(text[offset]) || inside_crlf(text, offset) ||
      text.substr(0, offset).ends_with("\u200d")) return false;
  // A prefix chain may start far outside the current window. Inspect just
  // the preceding scalar, never walk backwards through the whole chain.
  if (is_utf8_continuation(text[offset - 1])) {
    auto before = offset - 1;
    while (before && offset - before < 4 && is_utf8_continuation(text[before])) --before;
    if (text_prepend(read(text.substr(0, offset), before))) return false;
  }
  // A joiner can absorb one indicator, and combining marks do not reset
  // pairing. Counting adjacent indicators cannot establish a safe restart.
  if (text.size() - offset > 4) text.remove_suffix(text.size() - offset - 4);
  const auto value = read(text, offset);
  return !is_combining_mark(value) && !is_variation_selector(value) &&
         !is_zero_width_joiner(value) && !is_regional_indicator(value);
}

std::size_t next_grapheme_boundary(std::string_view text, std::size_t offset) {
  auto next = offset;
  bool pair_pending = false, joined = false, prefix = false;
  while (next < text.size()) {
    const auto previous = next;
    const auto current = read(text, next);
    if (text_direction_control(current)) return previous == offset ? next : previous;
    // Decode once, including after a ZWJ. A consumed joiner or indicator
    // cannot start another pair. A hard break always owns its own stop.
    if (joined) {
      if (text_hard_break(current)) return previous;
      joined = false;
      prefix = text_prepend(current);
      if (prefix) pair_pending = false;
      continue;
    }
    if (is_zero_width_joiner(current)) {
      joined = true;
      prefix = false;
      continue;
    }
    if (previous == offset || (prefix && !stops_prepend(current))) {
      if (text_hard_break(current)) return next + (inside_crlf(text, next) ? 1U : 0U);
      prefix = text_prepend(current);
      pair_pending = is_regional_indicator(current);
      continue;
    }
    if (is_combining_mark(current) || is_variation_selector(current)) continue;
    if (pair_pending && is_regional_indicator(current)) {
      pair_pending = false;
      continue;
    }
    return previous;
  }
  return text.size();
}

} // namespace cgpui::detail
