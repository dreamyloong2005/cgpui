#include "reader_internal.hpp"

#include <algorithm>
#include <limits>

namespace cgpui::media::avi {
namespace {
// At most 4 MiB of picture descriptors and 8 MiB of PCM packet descriptors.
constexpr std::size_t per_track = 524'288;
constexpr std::uint32_t max_jpeg_bytes = 16 * 1024 * 1024;
constexpr auto max_number = std::numeric_limits<std::uint32_t>::max();
constexpr auto max_duration = std::chrono::hours(24 * 7);

Result<void> add(Index& index, const Description& info, const Chunk& chunk) {
  const auto id = static_cast<int>(chunk.id & 255u);
  const auto digit = static_cast<int>((chunk.id >> 8) & 255u);
  if (id < '0' || id > '9' || digit < '0' || digit > '9') return {}; // JUNK, ix00, etc.
  const auto stream = (id - '0') * 10 + digit - '0';
  const auto suffix = chunk.id >> 16;
  if (stream == info.video.stream && (suffix == tag("00db") >> 16 || suffix == tag("00dc") >> 16)) {
    if (index.frames.size() >= per_track) return std::unexpected(Error::limit);
    if (info.mjpeg && suffix != tag("00dc") >> 16) return std::unexpected(Error::corrupt);
    if (!chunk.size) {
      // AVI null frames hold the previous picture for one more stream tick.
      if (index.frames.empty()) return std::unexpected(Error::corrupt);
      index.frames.push_back(index.frames.back());
    } else {
      if (info.mjpeg) {
        if (chunk.size > max_jpeg_bytes) return std::unexpected(Error::limit);
      } else if (chunk.size != info.stride * info.format.height) return std::unexpected(Error::corrupt);
      const auto header = chunk.data.begin - 8;
      if (header > max_number) return std::unexpected(Error::limit);
      index.frames.push_back({static_cast<std::uint32_t>(header), chunk.size});
    }
  } else if (stream == info.audio.stream && suffix == tag("00wb") >> 16) {
    const auto align = 2 * info.format.channels;
    if (!chunk.size) return {};
    if (chunk.size % align) return std::unexpected(Error::corrupt);
    if (index.packets.size() >= per_track) return std::unexpected(Error::limit);
    const auto first = index.packets.empty() ? info.audio.start : index.packets.back().end;
    const auto count = chunk.size / align;
    if (count > max_number - first) return std::unexpected(Error::limit);
    index.packets.push_back({chunk.data.begin, first, first + count});
  } else return std::unexpected(Error::unsupported);
  return {};
}

Result<void> scan(File& file, const Description& info, Range range, Index& index,
                  std::stop_token stop, bool record) {
  while (range.begin != range.end) {
    auto chunk = file.packet(range, info.mjpeg, stop);
    if (!chunk) return std::unexpected(chunk.error());
    if (chunk->type == tag("rec ")) {
      if (record) return std::unexpected(Error::corrupt);
      if (auto ok = scan(file, info, chunk->data, index, stop, true); !ok) return ok;
    } else if (auto ok = add(index, info, *chunk); !ok) return ok;
  }
  return {};
}
} // namespace

Time video_time(const Track& video, std::size_t frame) {
  // The validated absolute frame number and scale both fit in 32 bits.
  // Divide before converting to microseconds, retaining the remainder for
  // fractional frame rates (e.g. 30000/1001) without cumulative drift.
  const auto ticks = (std::uint64_t{video.start} + frame) * video.scale;
  const auto seconds = ticks / video.rate;
  if (seconds > 7 * 24 * 3600) return Time::max();
  return Time(seconds * 1'000'000 + ticks % video.rate * 1'000'000 / video.rate);
}

Time audio_time(const Format& format, std::uint32_t frame) {
  return Time(frame * 1'000'000LL / format.sample_rate);
}

Result<Index> index_movie(File& file, Description& info, Range movie, std::stop_token stop) {
  Index index;
  if (auto ok = scan(file, info, movie, index, stop, false); !ok) return std::unexpected(ok.error());
  if (index.frames.empty() || (info.video.length && info.video.length != index.frames.size()))
    return std::unexpected(Error::corrupt);
  if (index.frames.size() > max_number - info.video.start) return std::unexpected(Error::limit);
  auto duration = video_time(info.video, index.frames.size());
  if (info.audio.stream != -1) {
    if (index.packets.empty()) return std::unexpected(Error::corrupt);
    const auto end = index.packets.back().end;
    if (info.audio.length && end - info.audio.start != info.audio.length)
      return std::unexpected(Error::corrupt);
    duration = std::max(duration, audio_time(info.format, end));
  }
  if (duration > max_duration) return std::unexpected(Error::limit);
  info.format.video_start = video_time(info.video, 0);
  info.format.duration = duration;
  return index;
}

} // namespace cgpui::media::avi
