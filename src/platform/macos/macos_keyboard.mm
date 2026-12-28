#include "macos_input_internal.hpp"
#include "macos_window_internal.hpp"

#include <cctype>

namespace cgpui {
namespace {

std::uint32_t special_key(std::uint16_t key_code) {
  switch (key_code) {
    case 36: return 0x0D;
    case 48: return 0x09;
    case 51: return 0x08;
    case 53: return 0x1B;
    case 76: return 0x0D;  // Keypad Enter
    // F1 through F12 have nonconsecutive macOS virtual key codes.
    case 122: return 0x70;
    case 120: return 0x71;
    case 99: return 0x72;
    case 118: return 0x73;
    case 96: return 0x74;
    case 97: return 0x75;
    case 98: return 0x76;
    case 100: return 0x77;
    case 101: return 0x78;
    case 109: return 0x79;
    case 103: return 0x7A;
    case 111: return 0x7B;
    case 115: return 0x24;
    case 116: return 0x21;
    case 117: return 0x2E;
    case 119: return 0x23;
    case 121: return 0x22;
    case 123: return 0x25;
    case 124: return 0x27;
    case 125: return 0x28;
    case 126: return 0x26;
    default: return key_code;
  }
}

std::uint32_t logical_key(std::uint16_t key_code, const std::string& text, bool shift) {
  if (text.empty()) return special_key(key_code);
  const auto first = static_cast<unsigned char>(text.front());
  if ((key_code == 48 && first == NSBackTabCharacter) ||
      (key_code == 76 && first == NSEnterCharacter)) return special_key(key_code);
  // charactersIgnoringModifiers still applies Shift. Keep number-row
  // shortcuts distinct from navigation (e.g. '!' and Page Up are both 33).
  // AppKit delivers the actual typed character separately via insertText:.
  if (shift && text.size() == 1 && first < 0x80 && std::ispunct(first)) {
    switch (key_code) {
      case 18: return '1';
      case 19: return '2';
      case 20: return '3';
      case 21: return '4';
      case 23: return '5';
      case 22: return '6';
      case 26: return '7';
      case 28: return '8';
      case 25: return '9';
      case 29: return '0';
    }
  }
  if (first < 0x80) return static_cast<std::uint32_t>(std::toupper(first));
  if ((first & 0xE0) == 0xC0 && text.size() >= 2) {
    return ((first & 0x1F) << 6) |
        (static_cast<unsigned char>(text[1]) & 0x3F);
  }
  if ((first & 0xF0) == 0xE0 && text.size() >= 3) {
    const auto scalar = ((first & 0x0F) << 12) |
        ((static_cast<unsigned char>(text[1]) & 0x3F) << 6) |
        (static_cast<unsigned char>(text[2]) & 0x3F);
    // AppKit encodes navigation and function keys as private-use scalars.
    if (scalar >= NSUpArrowFunctionKey && scalar <= NSModeSwitchFunctionKey) {
      const auto mapped = special_key(key_code);
      if (mapped != key_code) return mapped;
    }
    return scalar;
  }
  if ((first & 0xF8) == 0xF0 && text.size() >= 4) {
    return ((first & 0x07) << 18) |
        ((static_cast<unsigned char>(text[1]) & 0x3F) << 12) |
        ((static_cast<unsigned char>(text[2]) & 0x3F) << 6) |
        (static_cast<unsigned char>(text[3]) & 0x3F);
  }
  return special_key(key_code);
}

}  // namespace

bool macos_modifier_key_pressed(std::uint16_t key_code, std::uint64_t flags) {
  const auto modifiers = static_cast<NSEventModifierFlags>(flags);
  switch (key_code) {
    case 54:
    case 55: return (modifiers & NSEventModifierFlagCommand) != 0;
    case 56:
    case 60: return (modifiers & NSEventModifierFlagShift) != 0;
    case 57: return (modifiers & NSEventModifierFlagCapsLock) != 0;
    case 58:
    case 61: return (modifiers & NSEventModifierFlagOption) != 0;
    case 59:
    case 62: return (modifiers & NSEventModifierFlagControl) != 0;
    default: return false;
  }
}

KeyboardKey macos_translate_key_event(
    std::uint16_t key_code,
    std::string text,
    std::uint64_t flags,
    bool pressed,
    bool repeat) {
  const auto modifiers = static_cast<NSEventModifierFlags>(flags);
  const bool command = (modifiers & NSEventModifierFlagCommand) != 0;
  const bool shift = (modifiers & NSEventModifierFlagShift) != 0;
  return KeyboardKey{
      .key_code = logical_key(key_code, text, shift),
      .action = pressed ? KeyAction::pressed : KeyAction::released,
      .modifiers = KeyboardModifiers{
          .shift = shift,
          .control = (modifiers & NSEventModifierFlagControl) != 0,
          .alt = (modifiers & NSEventModifierFlagOption) != 0,
          .super = command,
      },
      .scan_code = key_code,
      .repeat_count = static_cast<std::uint16_t>(repeat ? 2 : 1),
      .repeated = repeat,
      .system = command,
  };
}

void MacOSWindow::keyboard_key(NSEvent* event, bool pressed) {
  NSString* characters = [event charactersIgnoringModifiers];
  const char* utf8 = characters == nil ? nullptr : [characters UTF8String];
  callback_(macos_translate_key_event(
      [event keyCode],
      utf8 == nullptr ? std::string{} : std::string{utf8},
      [event modifierFlags],
      pressed,
      [event isARepeat]));
}

}  // namespace cgpui
