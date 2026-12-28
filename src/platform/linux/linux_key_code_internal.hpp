#pragma once

#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include <cstdint>

namespace cgpui {
namespace linux_key_detail {

// CGPUI shortcuts use uppercase letters and virtual-key numbers, not
// evdev codes or Unicode punctuation (e.g. '.' would alias Delete).
constexpr std::uint32_t logical_code(xkb_keysym_t sym) {
  if (sym >= XKB_KEY_a && sym <= XKB_KEY_z) return 'A' + sym - XKB_KEY_a;
  if ((sym >= XKB_KEY_A && sym <= XKB_KEY_Z) ||
      (sym >= XKB_KEY_0 && sym <= XKB_KEY_9)) return sym;
  if (sym >= XKB_KEY_F1 && sym <= XKB_KEY_F24) return 112 + sym - XKB_KEY_F1;
  if (sym >= XKB_KEY_KP_0 && sym <= XKB_KEY_KP_9) return 96 + sym - XKB_KEY_KP_0;
  switch (sym) {
    case XKB_KEY_NoSymbol: return 0;
    case XKB_KEY_BackSpace: return 8;
    case XKB_KEY_Tab: case XKB_KEY_ISO_Left_Tab: case XKB_KEY_KP_Tab: return 9;
    case XKB_KEY_Clear: case XKB_KEY_KP_Begin: return 12;
    case XKB_KEY_Return: case XKB_KEY_KP_Enter: return 13;
    case XKB_KEY_Shift_L: case XKB_KEY_Shift_R: return 16;
    case XKB_KEY_Control_L: case XKB_KEY_Control_R: return 17;
    case XKB_KEY_Alt_L: case XKB_KEY_Alt_R: return 18;
    case XKB_KEY_Pause: return 19;
    case XKB_KEY_Caps_Lock: return 20;
    case XKB_KEY_Escape: return 27;
    case XKB_KEY_space: case XKB_KEY_KP_Space: return 32;
    case XKB_KEY_Page_Up: case XKB_KEY_KP_Page_Up: return 33;
    case XKB_KEY_Page_Down: case XKB_KEY_KP_Page_Down: return 34;
    case XKB_KEY_End: case XKB_KEY_KP_End: return 35;
    case XKB_KEY_Home: case XKB_KEY_KP_Home: return 36;
    case XKB_KEY_Left: case XKB_KEY_KP_Left: return 37;
    case XKB_KEY_Up: case XKB_KEY_KP_Up: return 38;
    case XKB_KEY_Right: case XKB_KEY_KP_Right: return 39;
    case XKB_KEY_Down: case XKB_KEY_KP_Down: return 40;
    case XKB_KEY_Print: return 44;
    case XKB_KEY_Insert: case XKB_KEY_KP_Insert: return 45;
    case XKB_KEY_Delete: case XKB_KEY_KP_Delete: return 46;
    case XKB_KEY_Super_L: return 91;
    case XKB_KEY_Super_R: return 92;
    case XKB_KEY_Menu: return 93;
    case XKB_KEY_KP_Multiply: return 106;
    case XKB_KEY_KP_Add: return 107;
    case XKB_KEY_KP_Separator: return 108;
    case XKB_KEY_KP_Subtract: return 109;
    case XKB_KEY_KP_Decimal: return 110;
    case XKB_KEY_KP_Divide: return 111;
    case XKB_KEY_Num_Lock: return 144;
    case XKB_KEY_Scroll_Lock: return 145;
    case XKB_KEY_semicolon: return 186;
    case XKB_KEY_equal: return 187;
    case XKB_KEY_comma: return 188;
    case XKB_KEY_minus: return 189;
    case XKB_KEY_period: return 190;
    case XKB_KEY_slash: return 191;
    case XKB_KEY_grave: return 192;
    case XKB_KEY_bracketleft: return 219;
    case XKB_KEY_backslash: return 220;
    case XKB_KEY_bracketright: return 221;
    case XKB_KEY_apostrophe: return 222;
    // Keep other keysyms distinct without aliasing a command or raw scan.
    default: return 0x80000000U | sym;
  }
}

} // namespace linux_key_detail

// This private helper is shared by two independently built XKB backends.
// Do not change the state: text input still needs every effective modifier.
inline std::uint32_t linux_key_code(xkb_state* state, xkb_keycode_t code) {
  if (!state) return 0;
  const auto layout = xkb_state_key_get_layout(state, code);
  if (layout == XKB_LAYOUT_INVALID) return 0;
  const xkb_keysym_t* base = nullptr;
  if (xkb_keymap_key_get_syms_by_level(
          xkb_state_get_keymap(state), code, layout, 0, &base) != 1) return 0;
  // Use the base level even with Ctrl/Shift (Shift+1 is not PageUp).
  // Keypad navigation is the exception: NumLock must not turn '4' into Left.
  auto sym = base[0];
  if (sym >= XKB_KEY_KP_Home && sym <= XKB_KEY_KP_Delete)
    sym = xkb_state_key_get_one_sym(state, code);
  return linux_key_detail::logical_code(sym);
}

} // namespace cgpui
