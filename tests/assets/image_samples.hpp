#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace image_samples {
inline std::vector<std::uint8_t> decode_base64(std::string_view encoded) {
  const auto value = [](char character) -> int {
    if (character >= 'A' && character <= 'Z') return character - 'A';
    if (character >= 'a' && character <= 'z') return character - 'a' + 26;
    if (character >= '0' && character <= '9') return character - '0' + 52;
    if (character == '+') return 62;
    if (character == '/') return 63;
    return -1;
  };
  std::vector<std::uint8_t> bytes;
  int accumulator = 0;
  int bits = -8;
  for (const char character : encoded) {
    if (character == '=') break;
    const int next = value(character);
    if (next < 0) continue;
    accumulator = (accumulator << 6) | next;
    bits += 6;
    if (bits >= 0) {
      bytes.push_back(static_cast<std::uint8_t>((accumulator >> bits) & 0xff));
      bits -= 8;
    }
  }
  return bytes;
}

inline std::vector<std::uint8_t> png_bytes() {
  return decode_base64(
      "iVBORw0KGgoAAAANSUhEUgAAAAIAAAABCAYAAAD0In+KAAAAAXNSR0IArs4c6QAA"
      "AARnQU1BAACxjwv8YQUAAAAJcEhZcwAADsMAAA7DAcdvqGQAAAAOSURBVBhXY/jP"
      "wPAfBAEQ+AP9OGZFWQAAAABJRU5ErkJggg==");
}

inline void append(std::vector<std::uint8_t>& bytes, const std::vector<std::uint8_t>& tail) {
  bytes.insert(bytes.end(), tail.begin(), tail.end());
}

inline std::vector<std::uint8_t> animated_gif(std::uint16_t repeat_count) {
  std::vector<std::uint8_t> bytes{
      'G', 'I', 'F', '8', '9', 'a', 1, 0, 1, 0, 0x80, 0, 0,
      0,   0,   0,   255, 255, 255};
  append(bytes, {0x21, 0xff, 0x0b, 'N', 'E', 'T', 'S', 'C', 'A', 'P',
                 'E', '2', '.', '0', 0x03, 0x01,
                 static_cast<std::uint8_t>(repeat_count & 0xff),
                 static_cast<std::uint8_t>(repeat_count >> 8), 0x00});
  const auto frame = [&](std::uint16_t delay_centiseconds) {
    append(bytes,
           {0x21, 0xf9, 0x04, 0x00,
            static_cast<std::uint8_t>(delay_centiseconds & 0xff),
            static_cast<std::uint8_t>(delay_centiseconds >> 8), 0x00, 0x00});
    append(bytes, {0x2c, 0, 0, 0, 0, 1, 0, 1, 0, 0,
                   0x02, 0x01, 0x4c, 0x00});
  };
  frame(5);
  frame(10);
  bytes.push_back(0x3b);
  return bytes;
}
} // namespace image_samples
