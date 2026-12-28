#pragma once

#include "cgpui/maps/archive.hpp"

#include <cstddef>
#include <cstdint>
#include <istream>
#include <span>
#include <vector>

namespace cgpui::maps::zip {

using Bytes = std::span<const std::uint8_t>;
inline constexpr std::size_t local_header_size = 30;

struct Tile {
  std::string name;
  std::uint32_t offset, size, crc;
  std::uint16_t version, flags;
  std::uint16_t local_extra = 0;
};

// Field offsets are relative to a size-checked record, never the file.
[[nodiscard]] constexpr std::uint16_t u16(Bytes b, std::size_t at) {
  return static_cast<std::uint16_t>(b[at] | (b[at + 1] << 8));
}

[[nodiscard]] constexpr std::uint32_t u32(Bytes b, std::size_t at) {
  return u16(b, at) | (static_cast<std::uint32_t>(u16(b, at + 2)) << 16);
}

[[nodiscard]] bool supported_extra(Bytes extra);
[[nodiscard]] bool read(std::istream& input, std::span<std::uint8_t> bytes);

} // namespace cgpui::maps::zip

namespace cgpui::maps {

struct ArchiveSource::Index {
  explicit Index(const std::filesystem::path& path);
  std::filesystem::path file;
  std::uint64_t size;
  std::vector<zip::Tile> tiles;
};

} // namespace cgpui::maps
