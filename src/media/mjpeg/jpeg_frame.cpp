#include "jpeg_frame_internal.hpp"
#include "jpeg_scan_internal.hpp"

#include <algorithm>
#include <array>

namespace cgpui::media::mjpeg {
namespace {
unsigned word(Bytes bytes, std::size_t at) {
  return (unsigned{bytes[at]} << 8) | bytes[at + 1];
}

// AVI encoders can omit tables, or combine two fields in one packet. Neither
// is a complete picture for our still-image decoder. Verify table references
// before decoding; the image codec owns the actual compressed coefficients.
struct Tables {
  std::array<bool, 4> quant{};
  std::array<Codes, 4> dc{}, ac{};

  bool quantization(Bytes b) {
    if (b.empty() || b.size() % 65) return false;
    while (!b.empty()) {
      if (b[0] >= quant.size() || std::ranges::contains(b.subspan(1, 64), 0)) return false;
      quant[b[0]] = true;
      b = b.subspan(65);
    }
    return true;
  }

  bool huffman(Bytes b) {
    if (b.empty()) return false;
    while (!b.empty()) {
      if (b.size() < 17 || (b[0] & ~0x13)) return false;
      const bool is_ac = (b[0] & 16) != 0;
      unsigned count = 0;
      for (auto n : b.subspan(1, 16)) count += n;
      if (!count || count > 256 || b.size() < 17 + count) return false;
      for (auto value : b.subspan(17, count)) {
        if (!is_ac && value > 11) return false;
        if (is_ac && ((value & 15) > 10 || (!(value & 15) && value && value != 0xf0))) return false;
      }
      auto& codes = (is_ac ? ac : dc)[b[0] & 3];
      if (!codes.assign(b.subspan(1, 16), b.subspan(17, count))) return false;
      b = b.subspan(17 + count);
    }
    return true;
  }

  bool scan(Bytes frame, Bytes scan, Bytes data, std::stop_token stop) const {
    if (frame.empty()) return false;
    const unsigned channels = frame[5];
    if (scan.size() != 4 + channels * 2 || scan[0] != channels ||
        word(scan, scan.size() - 3) != 63 || scan.back() != 0) return false;
    std::array<Component, 3> components;
    unsigned blocks = 0, max_x = 1, max_y = 1;
    for (unsigned i = 0; i < channels; ++i) {
      const auto id = frame[6 + i * 3];
      const auto factors = frame[7 + i * 3];
      const unsigned x = factors >> 4, y = factors & 15;
      if (!x || !y || x > 4 || y > 4) return false;
      blocks += x * y;
      const auto q = frame[8 + i * 3];
      const auto h = scan[2 + i * 2];
      if (scan[1 + i * 2] != id || q >= quant.size() || !quant[q] || (h & ~0x33)) return false;
      if (dc[h >> 4].symbols.empty() || ac[h & 3].symbols.empty()) return false;
      components[i] = {&dc[h >> 4], &ac[h & 3], channels == 1 ? 1 : x * y};
      if (channels != 1) {
        max_x = std::max(max_x, x);
        max_y = std::max(max_y, y);
      }
      for (unsigned j = 0; j < i; ++j)
        if (id == frame[6 + j * 3]) return false;
    }
    if (blocks > 10) return false;
    const auto columns = (word(frame, 3) + 8 * max_x - 1) / (8 * max_x);
    const auto rows = (word(frame, 1) + 8 * max_y - 1) / (8 * max_y);
    return complete_scan(data, std::span(components).first(channels), columns, rows, stop);
  }
};
} // namespace

bool single_picture(Bytes data, std::uint32_t width, std::uint32_t height, std::stop_token stop) {
  if (data.size() < 2 || word(data, 0) != 0xffd8) return false;
  data = data.subspan(2);
  Tables tables;
  Bytes frame;
  while (data.size() >= 4 && data[0] == 0xff) {
    if (stop.stop_requested()) return false;
    const auto marker = data[1];
    const auto length = word(data, 2);
    if (length < 2 || length + 2 > data.size()) return false;
    const auto body = data.subspan(4, length - 2);
    data = data.subspan(length + 2);
    if (marker == 0xc0) {
      if (!frame.empty() || body.size() < 6 || body[0] != 8 || word(body, 1) != height ||
          word(body, 3) != width || (body[5] != 1 && body[5] != 3) || body.size() != 6u + 3u * body[5])
        return false;
      frame = body;
    } else if (marker == 0xdb) {
      if (!tables.quantization(body)) return false;
    } else if (marker == 0xc4) {
      if (!tables.huffman(body)) return false;
    } else if (marker == 0xda) {
      return tables.scan(frame, body, data, stop);
    } else if (marker != 0xfe && (marker < 0xe0 || marker > 0xef)) return false;
  }
  return false;
}

} // namespace cgpui::media::mjpeg
