#pragma once

#include "cgpui/maps/vector.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string_view>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace mvt_fixture {
using Bytes = std::vector<std::uint8_t>;

// Hand-encode the public MVT protobuf wire format, independent of the reader.
inline void varint(Bytes& out, std::uint64_t value) {
  while (value >= 128) {
    out.push_back(static_cast<std::uint8_t>(value | 128));
    value >>= 7;
  }
  out.push_back(static_cast<std::uint8_t>(value));
}

inline Bytes words(std::initializer_list<std::uint32_t> values) {
  Bytes out;
  for (auto n : values) varint(out, n);
  return out;
}

inline void field(Bytes& out, unsigned number, const Bytes& data) {
  varint(out, 8 * number + 2);
  varint(out, data.size());
  out.insert(out.end(), data.begin(), data.end());
}

inline Bytes message(unsigned number, const Bytes& data) {
  Bytes result;
  field(result, number, data);
  return result;
}

inline void text(Bytes& out, unsigned number, std::string_view value) {
  field(out, number, Bytes(value.begin(), value.end()));
}

inline Bytes feature(unsigned type, const Bytes& geometry, const Bytes& tags = {}) {
  Bytes item;
  field(item, 4, geometry);
  varint(item, 3 * 8);
  varint(item, type);
  if (!tags.empty()) field(item, 2, tags);
  return item;
}

// Deliberately place version and name after all features and tags.
inline void layer(Bytes& tile, std::string_view name, Bytes body, unsigned extent = 256, unsigned version = 2) {
  text(body, 1, name);
  varint(body, 5 * 8);
  varint(body, extent);
  varint(body, 15 * 8);
  varint(body, version);
  field(tile, 3, body);
}

inline Bytes single(const Bytes& item) {
  Bytes tile;
  layer(tile, "spots", message(2, item));
  return tile;
}

inline bool pixel(const cgpui::DecodedImageBitmap& tile, unsigned x, unsigned y,
                  std::array<int, 4> expected, int tolerance = 0) {
  if (tile.format != cgpui::ImageFormat::rgba8_unorm || tile.width != 256 || tile.height != 256 ||
      tile.stride != 1024 || tile.pixels.size() != 256 * 1024) return false;
  for (unsigned i = 0; i < 4; ++i)
    if (std::abs(tile.pixels[1024 * y + 4 * x + i] - expected[i]) > tolerance) return false;
  return true;
}
} // namespace mvt_fixture
