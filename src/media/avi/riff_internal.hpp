#pragma once

#include "../avi_source_internal.hpp"

#include <array>
#include <span>

namespace cgpui::media::avi {

using Offset = std::uint64_t;
using Byte = std::uint8_t;
using Tag = std::uint32_t;

constexpr Tag tag(const char (&s)[5]) {
  return Tag(s[0]) | Tag(s[1]) << 8 | Tag(s[2]) << 16 | Tag(s[3]) << 24;
}
constexpr std::uint16_t u16(const Byte* p) {
  return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}
constexpr std::uint32_t u32(const Byte* p) {
  return u16(p) | (std::uint32_t(u16(p + 2)) << 16);
}

struct Range {
  Offset begin = 0, end = 0;
};

struct Chunk {
  Tag id = 0, type = 0;
  Range data;
  std::uint32_t size = 0;
};

// Borrowed from the enclosing, immovable local decoder. An indexed reader
// neither constructs a file buffer nor keeps its read and seek code reachable.
struct LocalSource {
  virtual Result<void> read(Offset at, std::span<Byte> bytes) = 0;

 protected:
  ~LocalSource() = default;
};

class File {
 public:
  Result<Range> open(LocalSource& input, Offset end, std::stop_token stop);
  Result<Range> open(std::unique_ptr<IndexedSource> source, std::stop_token stop);
  bool indexed() const;
  bool cancelled(std::stop_token stop) const;
  Result<void> read(Offset at, std::span<Byte> bytes, std::stop_token stop);
  Result<Chunk> next(Range& parent, std::stop_token stop);
  Result<Chunk> packet(Range& parent, bool mjpeg, std::stop_token stop);
  Result<void> verify(Offset header, Tag id, std::uint32_t size, std::stop_token stop);

 private:
  Result<Range> root(Offset end, std::stop_token stop);
  Result<Record> header_at(Offset at, std::stop_token stop);
  std::unique_ptr<IndexedSource> source_;
  LocalSource* local_ = nullptr;
  std::size_t chunks_ = 0;
};

} // namespace cgpui::media::avi
