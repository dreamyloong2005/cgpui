#include "linux_key_code_internal.hpp"
#include "x11_keyboard_internal.hpp"

#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  // Build the real evdev map with no connection to an X server. The second
  // layout swaps Y/Z so a hard-coded scan-to-letter table cannot pass.
  X11KeyboardState keyboard;
  keyboard.context = xkb_context_new(XKB_CONTEXT_NO_ENVIRONMENT_NAMES);
  CHECK(keyboard.context);
  const xkb_rule_names names{.rules = "evdev", .model = "pc105", .layout = "us,de"};
  keyboard.keymap = xkb_keymap_new_from_names(keyboard.context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
  CHECK(keyboard.keymap);
  keyboard.state = xkb_state_new(keyboard.keymap);
  CHECK(keyboard.state);

  struct Example { std::uint8_t scan; std::uint32_t logical; };
  // Evdev values here intentionally overlap UI commands: mute is not F2,
  // G is not PageDown, H is not End, and K is not the Left arrow.
  const Example cases[]{
      {1, 27}, {14, 8}, {15, 9}, {28, 13}, {57, 32}, {60, 113}, {88, 123},
      {102, 36}, {103, 38}, {104, 33}, {105, 37}, {106, 39}, {107, 35},
      {108, 40}, {109, 34}, {110, 45}, {111, 46}, {96, 13},
      {34, 'G'}, {35, 'H'}, {37, 'K'}, {52, 190}, {21, 'Y'}, {44, 'Z'}};
  for (const auto [scan, logical] : cases) {
    const auto code = static_cast<std::uint8_t>(scan + 8);
    CHECK(linux_key_code(keyboard.state, code) == logical);
    const auto press = x11_translate_key(keyboard, code, true);
    const auto release = x11_translate_key(keyboard, code, false);
    CHECK(press.key.key_code == logical && release.key.key_code == logical);
    CHECK(press.key.scan_code == code && release.key.scan_code == code);
    CHECK(press.key.action == KeyAction::pressed && release.key.action == KeyAction::released);
    CHECK(release.text.empty());
  }

  CHECK(x11_translate_key(keyboard, 37, true).key.modifiers.control);
  for (const auto [code, letter] : {Example{41, 'F'}, Example{58, 'M'}}) {
    const auto press = x11_translate_key(keyboard, code, true);
    CHECK(press.key.modifiers.control && press.key.key_code == letter);
    CHECK(x11_translate_key(keyboard, code, false).key.key_code == letter);
  }
  CHECK(!x11_translate_key(keyboard, 37, false).key.modifiers.control);
  CHECK(x11_translate_key(keyboard, 50, true).key.key_code == 16);
  const auto one = x11_translate_key(keyboard, 10, true);
  CHECK(one.key.modifiers.shift && one.key.key_code == '1' && one.text == "!");
  CHECK(x11_translate_key(keyboard, 10, false).key.key_code == '1');
  CHECK(x11_translate_key(keyboard, 23, true).key.key_code == 9);
  CHECK(x11_translate_key(keyboard, 23, false).key.key_code == 9);
  CHECK(!x11_translate_key(keyboard, 50, false).key.modifiers.shift);
  CHECK(linux_key_code(keyboard.state, 83) == 37); // KP_Left
  const auto num = xkb_keymap_mod_get_index(keyboard.keymap, XKB_MOD_NAME_NUM);
  CHECK(num < 32);
  xkb_state_update_mask(keyboard.state, 0, 0, 1U << num, 0, 0, 0);
  CHECK(linux_key_code(keyboard.state, 83) == 100); // KP_4, not Left
  xkb_state_update_mask(keyboard.state, 0, 0, 0, 0, 0, 1);
  CHECK(linux_key_code(keyboard.state, 29) == 'Z');
  CHECK(linux_key_code(keyboard.state, 52) == 'Y');
  CHECK(linux_key_code(keyboard.state, 113 + 8) != 113);
  CHECK(linux_key_code(nullptr, 37) == 0 && linux_key_code(keyboard.state, 0) == 0);
  return 0;
}
