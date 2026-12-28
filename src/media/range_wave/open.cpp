#include "reader_internal.hpp"

#include <array>
#include <limits>
#include <utility>

namespace cgpui::media {
namespace {

using Header = std::array<std::uint8_t, range_wave::header_bytes>;

std::uint32_t word(const Header& h, unsigned i) {
  return h[i] | (std::uint32_t{h[i + 1]} << 8);
}

std::uint32_t dword(const Header& h, unsigned i) {
  return word(h, i) | (word(h, i + 2) << 16);
}

bool canonical(const Header& h) {
  const auto bytes = std::string_view(reinterpret_cast<const char*>(h.data()), h.size());
  return bytes.starts_with("RIFF") && bytes.substr(8, 8) == "WAVEfmt " && dword(h, 16) == 16 &&
         word(h, 20) == 1 && word(h, 34) == 16 && bytes.substr(36, 4) == "data";
}

} // namespace

Result<std::unique_ptr<Decoder>> open_range_wave(RangeGrant grant, std::stop_token stop) try {
  if (auto ok = byte_range::validate(grant, stop); !ok) return std::unexpected(ok.error());
  if (grant.bytes > std::uint64_t{8} + std::numeric_limits<std::uint32_t>::max())
    return std::unexpected(Error::limit);
  if (grant.bytes < range_wave::header_bytes + 2 || grant.bytes % 2) return std::unexpected(Error::corrupt);

  Header header{};
  if (auto ok = byte_range::fetch(grant, 0, header, stop); !ok) return std::unexpected(ok.error());
  if (!canonical(header)) return std::unexpected(Error::unsupported);
  const auto channels = word(header, 22), rate = dword(header, 24);
  if (!channels || channels > 2 || rate < 8000 || rate > 192000) return std::unexpected(Error::unsupported);
  const auto width = channels * 2;
  const auto bytes = grant.bytes - header.size();
  if (dword(header, 4) != grant.bytes - 8 || dword(header, 40) != bytes || bytes % width ||
      word(header, 32) != width || dword(header, 28) != rate * width) return std::unexpected(Error::corrupt);
  const auto frames = bytes / width;
  const Format format{.duration = Time(frames * 1'000'000 / rate), .sample_rate = rate, .channels = channels};
  return std::make_unique<range_wave::Reader>(std::move(grant), format, frames);
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
