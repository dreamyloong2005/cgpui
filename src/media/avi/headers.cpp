#include "reader_internal.hpp"

#include <algorithm>
#include <bit>

namespace cgpui::media::avi {
namespace {

Result<void> bitmap(Description& info, const Byte* p, std::uint32_t size) {
  if (size < 40 || u32(p) < 40 || u32(p) > size) return std::unexpected(Error::corrupt);
  const auto width = u32(p + 4);
  const auto height = std::bit_cast<std::int32_t>(u32(p + 8));
  const auto bits = u16(p + 14);
  const auto codec = u32(p + 16);
  info.mjpeg = codec == tag("MJPG");
  if (u16(p + 12) != 1 || (bits != 24 && bits != 32) || (codec && !info.mjpeg) ||
      (info.mjpeg && (bits != 24 || height < 0)))
    return std::unexpected(Error::unsupported);
  if (!width || !height) return std::unexpected(Error::corrupt);
  if (width > 8192 || height > 8192 || height < -8192) return std::unexpected(Error::limit);
  info.format.width = width;
  info.format.height = static_cast<std::uint32_t>(height > 0 ? height : -height);
  if (width * info.format.height > 16 * 1024 * 1024) return std::unexpected(Error::limit);
  // Compressed images are top-down. biSizeImage is not a packet length.
  if (info.mjpeg) return {};
  info.bottom_up = height > 0;
  info.bytes = bits / 8;
  info.stride = (width * info.bytes + 3u) & ~3u;
  if (u32(p + 20) && u32(p + 20) != info.stride * info.format.height)
    return std::unexpected(Error::corrupt);
  return {};
}

Result<void> pcm(Description& info, const Byte* p, std::uint32_t size, std::uint32_t sample_size) {
  if (size < 16 || size == 17 || (size >= 18 && u16(p + 16) > size - 18))
    return std::unexpected(Error::corrupt);
  const auto channels = u16(p + 2);
  const auto rate = u32(p + 4);
  if (!channels || channels > 2 || rate < 8000 || rate > 192000 || u16(p + 14) != 16)
    return std::unexpected(Error::unsupported);
  if (u16(p) == 0xfffe) {
    constexpr std::array<Byte, 16> pcm_guid{1, 0, 0, 0, 0, 0, 16, 0, 128, 0, 0, 170, 0, 56, 155, 113};
    if (size < 40 || u16(p + 16) < 22 || u16(p + 18) != 16 ||
        !std::ranges::equal(pcm_guid, std::span(p + 24, 16)))
      return std::unexpected(Error::unsupported);
    // Format carries no speaker map. Accept an unspecified layout or
    // the default front center (mono) / front left + right (stereo).
    const auto mask = u32(p + 20);
    if (mask && std::popcount(mask) != channels) return std::unexpected(Error::corrupt);
    if (mask && mask != (channels == 1 ? 0x4u : 0x3u)) return std::unexpected(Error::unsupported);
  } else if (u16(p) != 1) return std::unexpected(Error::unsupported);
  const auto align = 2u * channels;
  if (u16(p + 12) != align || u32(p + 8) != rate * align ||
      (sample_size && sample_size != align) || std::uint64_t{rate} * info.audio.scale != info.audio.rate)
    return std::unexpected(Error::corrupt);
  info.format.channels = channels;
  info.format.sample_rate = rate;
  return {};
}

Result<void> stream(File& file, Range list, int id, Description& info, std::stop_token stop) {
  Chunk header, format;
  while (list.begin != list.end) {
    const auto child = file.next(list, stop);
    if (!child) return std::unexpected(child.error());
    if (child->id == tag("strh")) {
      if (header.id) return std::unexpected(Error::corrupt);
      header = *child;
    } else if (child->id == tag("strf")) {
      if (format.id) return std::unexpected(Error::corrupt);
      format = *child;
    }
  }
  std::array<Byte, 48> h;
  std::array<Byte, 40> f{};
  if (header.size < h.size() || !format.size) return std::unexpected(Error::corrupt);
  if (auto ok = file.read(header.data.begin, h, stop); !ok) return ok;
  if (auto ok = file.read(format.data.begin, std::span(f).first(std::min<std::size_t>(f.size(), format.size)), stop);
      !ok) return ok;
  const auto kind = u32(h.data());
  if (kind != tag("vids") && kind != tag("auds")) return std::unexpected(Error::unsupported);
  auto& track = kind == tag("vids") ? info.video : info.audio;
  if (track.stream != -1) return std::unexpected(Error::unsupported);
  track = {id, u32(h.data() + 28), u32(h.data() + 32), u32(h.data() + 20), u32(h.data() + 24)};
  if (!track.scale || !track.rate) return std::unexpected(Error::corrupt);
  if (kind == tag("vids")) {
    if (1'000'000ULL * track.scale < track.rate) return std::unexpected(Error::unsupported);
    return bitmap(info, f.data(), format.size);
  }
  return pcm(info, f.data(), format.size, u32(h.data() + 44));
}

} // namespace

Result<Description> describe(File& file, Range header, std::stop_token stop) {
  Description info;
  Chunk main;
  int count = 0;
  while (header.begin != header.end) {
    const auto chunk = file.next(header, stop);
    if (!chunk) return std::unexpected(chunk.error());
    if (chunk->id == tag("avih")) {
      if (main.id) return std::unexpected(Error::corrupt);
      main = *chunk;
    } else if (chunk->type == tag("strl")) {
      if (count == 2) return std::unexpected(Error::unsupported);
      if (auto ok = stream(file, chunk->data, count++, info, stop); !ok) return std::unexpected(ok.error());
    }
  }
  std::array<Byte, 56> h;
  if (main.size < h.size()) return std::unexpected(Error::corrupt);
  if (auto ok = file.read(main.data.begin, h, stop); !ok) return std::unexpected(ok.error());
  if (info.video.stream == -1 || (u32(h.data() + 12) & 0x20)) // AVIF_MUSTUSEINDEX
    return std::unexpected(Error::unsupported);
  if (u32(h.data() + 24) != static_cast<unsigned>(count) ||
      u32(h.data() + 32) != info.format.width || u32(h.data() + 36) != info.format.height)
    return std::unexpected(Error::corrupt);
  const auto total = u32(h.data() + 16);
  if (total && info.video.length && total != info.video.length) return std::unexpected(Error::corrupt);
  if (total) info.video.length = total;
  return info;
}

} // namespace cgpui::media::avi
