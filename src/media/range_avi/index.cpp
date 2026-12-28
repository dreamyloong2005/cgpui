#include "source_internal.hpp"

#include <array>
#include <limits>

namespace cgpui::media::range_avi {
namespace {

std::uint32_t word(const std::uint8_t* p) {
  return p[0] | (std::uint32_t{p[1]} << 8) | (std::uint32_t{p[2]} << 16) | (std::uint32_t{p[3]} << 24);
}

bool tag(const std::uint8_t* p, std::string_view expected) {
  return std::string_view(reinterpret_cast<const char*>(p), 4) == expected;
}

} // namespace

Result<void> Source::prepare(std::stop_token stop) {
  if (bytes > std::uint64_t{8} + std::numeric_limits<std::uint32_t>::max()) return std::unexpected(Error::limit);
  if (bytes < 60 || bytes % 2) return std::unexpected(Error::corrupt);
  prefix_.resize(24);
  if (auto ok = byte_range::fetch(grant_, 0, prefix_, stop); !ok) return ok;
  const auto* p = prefix_.data();
  if (!tag(p, "RIFF") || !tag(p + 8, "AVI ") || !tag(p + 12, "LIST") || !tag(p + 20, "hdrl"))
    return std::unexpected(Error::unsupported);
  const auto length = word(p + 16);
  if (word(p + 4) != bytes - 8 || length < 4 || length % 2) return std::unexpected(Error::corrupt);
  first_ = std::uint64_t{32} + length;
  if (first_ > byte_range::window_bytes) return std::unexpected(Error::limit);
  if (first_ > bytes - 24) return std::unexpected(Error::corrupt);
  prefix_.resize(static_cast<std::size_t>(first_));
  if (auto ok = byte_range::fetch(grant_, 24, std::span(prefix_).subspan(24), stop); !ok) return ok;
  const auto* movie = prefix_.data() + first_ - 12;
  if (!tag(movie, "LIST") || !tag(movie + 8, "movi")) return std::unexpected(Error::unsupported);
  const auto size = word(movie + 4);
  if (size <= 4 || size % 2) return std::unexpected(Error::corrupt);
  table_ = first_ - 4 + size;
  if (table_ > bytes - 24) return std::unexpected(Error::corrupt);
  if (bytes - table_ - 8 > 16 * 1'048'576) return std::unexpected(Error::limit);
  std::array<std::uint8_t, 8> header{};
  if (auto ok = read(table_, header, stop); !ok) return ok;
  if (!tag(header.data(), "idx1")) return std::unexpected(Error::unsupported);
  entry_ = table_ + 8;
  if (word(header.data() + 4) != bytes - entry_ || (bytes - entry_) % 16) return std::unexpected(Error::corrupt);
  return {};
}

Result<avi::Record> Source::record(std::uint64_t header, std::stop_token stop) {
  // Accept one contiguous movi-relative index. Never seek to a supplied
  // offset: the decoder walks the preceding lengths and checks the real
  // packet header again on first use. No idx1 buffer proportional to size.
  if (entry_ >= bytes || header < first_ || header >= table_) return std::unexpected(Error::corrupt);
  std::array<std::uint8_t, 16> row{};
  if (auto ok = read(entry_, row, stop); !ok) return std::unexpected(ok.error());
  const auto* p = row.data();
  const auto flags = word(p + 4), offset = word(p + 8), length = word(p + 12);
  if (!length || (flags & ~0x10u) || offset != header - (first_ - 4)) return std::unexpected(Error::corrupt);
  const auto next = header + 8 + length + (length & 1u);
  if (next > table_ || (next == table_) != (entry_ + 16 == bytes)) return std::unexpected(Error::corrupt);
  entry_ += 16;
  return avi::Record{word(p), length};
}

} // namespace cgpui::media::range_avi
