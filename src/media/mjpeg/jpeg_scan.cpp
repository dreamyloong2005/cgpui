#include "jpeg_scan_internal.hpp"

namespace cgpui::media::mjpeg {

bool Codes::assign(Bytes counts, Bytes values) {
  unsigned code = 0, offset = 0;
  for (unsigned i = 0; i < 16; ++i) {
    code *= 2;
    first[i] = code;
    base[i] = offset;
    code += counts[i];
    if (code >= (1u << (i + 1))) return false; // All-ones code is reserved.
    end[i] = code;
    offset += counts[i];
  }
  symbols = values;
  return offset == values.size();
}

namespace {
// A still-image reader may zero-fill past a premature EOI. Walk only the
// Huffman code lengths and coefficient runs, without reconstructing pixels.
class Bits {
 public:
  explicit Bits(Bytes bytes) : bytes_(bytes) {}

  bool block(const Component& component) {
    unsigned size = 0;
    if (!symbol(*component.dc, size) || !skip(size)) return false;
    unsigned next = 1;
    while (next < 64) {
      unsigned run_size = 0;
      if (!symbol(*component.ac, run_size)) return false;
      if (!run_size) return true; // EOB
      // A zero-size non-EOB symbol is ZRL (0xf0), exactly 16 zeros.
      next += (run_size >> 4) + 1;
      if (next > 64 || !skip(run_size & 15)) return false;
    }
    return true;
  }

  bool finished() const {
    // Only alignment bits (ones) are allowed between the last MCU and EOI.
    return bytes_.empty() && count_ < 8 && (!count_ || (word_ >> (32 - count_)) == (1u << count_) - 1);
  }

 private:
  bool fill() {
    while (count_ < 16 && !bytes_.empty()) {
      const auto byte = bytes_.front();
      bytes_ = bytes_.subspan(1);
      if (byte == 0xff) {
        if (bytes_.empty() || bytes_.front() != 0) return false;
        bytes_ = bytes_.subspan(1);
      }
      word_ |= std::uint32_t{byte} << (24 - count_);
      count_ += 8;
    }
    return true;
  }

  bool skip(unsigned n) {
    if (count_ < n && (!fill() || count_ < n)) return false;
    word_ <<= n;
    count_ -= n;
    return true;
  }

  bool symbol(const Codes& table, unsigned& value) {
    if (count_ < 16 && !fill()) return false;
    for (unsigned i = 0; i < 16 && i < count_; ++i) {
      const auto code = word_ >> (31 - i);
      if (code >= table.end[i]) continue;
      value = table.symbols[table.base[i] + code - table.first[i]];
      return skip(i + 1);
    }
    return false;
  }

  Bytes bytes_;
  std::uint32_t word_ = 0;
  unsigned count_ = 0;
};
} // namespace

bool complete_scan(Bytes data, std::span<const Component> components,
                   unsigned columns, unsigned rows, std::stop_token stop) {
  if (data.size() < 3 || data[data.size() - 2] != 0xff || data.back() != 0xd9) return false;
  Bits bits(data.first(data.size() - 2));
  for (unsigned row = 0; row < rows; ++row) {
    if (stop.stop_requested()) return false;
    for (unsigned col = 0; col < columns; ++col)
      for (const auto& component : components)
        for (unsigned n = 0; n < component.blocks; ++n)
          if (!bits.block(component)) return false;
  }
  return bits.finished();
}

} // namespace cgpui::media::mjpeg
