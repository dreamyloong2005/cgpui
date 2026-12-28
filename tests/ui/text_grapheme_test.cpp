#include "cgpui/ui/detail/text_grapheme.hpp"
#include "cgpui/ui/text_model.hpp"

#include <initializer_list>
#include <string>
#include <string_view>

namespace {
using cgpui::detail::can_restart_grapheme;
using cgpui::detail::next_grapheme_boundary;

bool every_scalar() {
  // Independent encoding, with a non-zero start offset. Alternate EOF
  // and an ASCII sentinel after the last continuation.
  for (std::uint32_t cp = 0; cp <= 0x10ffff; ++cp) {
    if (cp >= 0xd800 && cp < 0xe000) continue;
    char bytes[6] = {'!', 0, 0, 0, 0, 0};
    const int count = cp < 128 ? 0 : cp < 2048 ? 1 : cp < 65536 ? 2 : 3;
    constexpr unsigned lead[]{0, 0xc0, 0xe0, 0xf0};
    auto remaining = cp;
    for (int i = count; i; --i) {
      bytes[1 + i] = static_cast<char>(0x80 | (remaining & 63));
      remaining >>= 6;
    }
    bytes[1] = static_cast<char>(lead[count] | remaining);
    const auto end = static_cast<std::size_t>(count + 2);
    const auto got = cgpui::detail::decode_codepoint({bytes, end + (cp & 1)}, 1);
    if (got.value != cp || got.next != end) return false;
  }
  return true;
}

// Explicit expectations: comparing two users of the same forward walker
// would not catch changes to the TextModel subset itself.
bool verify(std::initializer_list<std::string_view> clusters) {
  std::string text;
  for (const auto cluster : clusters) text += cluster;
  cgpui::TextModel model(text);
  model.set_selection(0, 0);
  std::size_t offset = 0;
  for (const auto cluster : clusters) {
    const auto end = offset + cluster.size();
    if (next_grapheme_boundary(text, offset) != end ||
        !model.move_cursor_next() || model.cursor() != end) return false;
    for (auto at = offset + 1; at < end; ++at)
      if (can_restart_grapheme(text, at)) return false;
    offset = end;
  }
  if (model.move_cursor_next() || next_grapheme_boundary(text, offset) != offset ||
      !can_restart_grapheme(text, 0) || !can_restart_grapheme(text, offset) ||
      can_restart_grapheme(text, offset + 1)) return false;
  for (auto it = clusters.end(); it != clusters.begin();) {
    offset -= (--it)->size();
    if (!model.move_cursor_previous() || model.cursor() != offset) return false;
  }
  return !model.move_cursor_previous();
}
} // namespace

int main() {
  if (!verify({"ב\u0591\u05b0\u05bd", "\u05be", "ש\u05bf\u05c1\u05c2", "\u05c3",
               "א\u05c4\u05c5\u05c7", "\u05c6", "י\ufb1e"})) return 11;
  if (!verify({"\u0712\u0711\u0730\u074a", "\u074d", "\u07ca\u07eb\u07f3\u07fd", "\u07f4",
               "\u0841\u0859\u085b", "\u085e", "\U0001e922\U0001e944\U0001e94a", "\U0001e94b"})) return 9;
  if (!verify({"\u200d\U0001e922\U0001e944", "\U0001e922", "!"})) return 10;
  if (!verify({"ب\u064e\u0651", "ت\u0650", "ن\u0670", "م\u06e2", "ب\u08f0", "،", "١"})) return 8;
  if (!verify({}) || !verify({"a", "中", "e\u0301\u1ab0\u1dc0\u20d0\ufe20", "☃️", "x\U000e0100"}))
    return 1;
  if (!verify({"x\u200d🇦", "🇧🇨", "🇩", "!", "🇦\u0301🇧", "🇨\ufe0f🇩", "🇪"})) return 2;
  // Skin tones are a Markdown-only extension, not part of TextModel.
  if (!verify({"👋", "🏽", "👩\u200d💻", "a\u200d"})) return 3;
  if (!can_restart_grapheme("a中", 1) || !can_restart_grapheme("海a", 3) ||
      can_restart_grapheme("🇦🇧🇨", 8)) return 4;
  // Pin both payload masks and TextModel's historical tolerance of raw
  // byte runs (Markdown rejects malformed UTF-8 at the document boundary).
  const auto check = [](std::string_view text, std::uint32_t value, std::size_t width) {
    const auto cp = cgpui::detail::decode_codepoint(text, 0);
    return cp.value == value && cp.next == width;
  };
  if (!check("", 0, 0) || !check("z", 'z', 1) ||
      !check("\xdf\xbf!", 0x7ff, 2) || !check("\xef\xbf\xbf!", 0xffff, 3) ||
      !check("\xf4\x8f\xbf\xbf!", 0x10ffff, 4) || !check("\xc0", 0xc0, 1) ||
      !check("\xe1\x81", 0x41, 2) || !check("\xff\x81\x82\x83\x84!", 0xff, 5)) return 5;
  // A joiner consumes exactly the next scalar. A stray continuation
  // after ASCII is not part of it, even when the ASCII was joined.
  if (!verify({"x\u200d\u200d", "a\u200d中\u0301\u200d🌊", "y"}) ||
      next_grapheme_boundary("x\u200da\x81!", 0) != 5 ||
      next_grapheme_boundary("x\u200d\xff\x81\x82\x83\x84!", 0) != 9) return 6;
  return every_scalar() ? 0 : 7;
}
