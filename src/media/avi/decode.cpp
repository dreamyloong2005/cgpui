#include "reader_internal.hpp"

#include <algorithm>
#include <bit>
#include <utility>

namespace cgpui::media::avi {

Result<void> Reader::seek(Time target, std::stop_token stop) {
  if (file_.cancelled(stop)) return std::unexpected(Error::cancelled);
  if (target < Time{} || target > info_.format.duration) return std::unexpected(Error::seek);
  // First video frame whose exclusive end is after the target.
  std::size_t first = 0, last = index_.frames.size();
  while (first != last) {
    const auto mid = first + (last - first) / 2;
    if (video_time(info_.video, mid + 1) <= target) first = mid + 1;
    else last = mid;
  }
  auto packet = index_.packets.end();
  auto sample = info_.audio.start;
  if (!index_.packets.empty() && target != info_.format.duration) {
    // Seek forward to a complete PCM sample frame. Keep the 64-bit result
    // until we know the target is within the (possibly shorter) audio track.
    const auto at = (target.count() * info_.format.sample_rate + 999'999) / 1'000'000;
    packet = std::ranges::upper_bound(index_.packets, at, {}, &Packet::end);
    if (packet != index_.packets.end())
      sample = std::max(packet->first, static_cast<std::uint32_t>(at));
  }
  if (file_.cancelled(stop)) return std::unexpected(Error::cancelled);
  target_ = target;
  frame_ = first;
  packet_ = static_cast<std::size_t>(packet - index_.packets.begin());
  sample_ = sample;
  pcm_continuation_ = false;
  return {};
}

Result<Sample> Reader::next(std::stop_token stop) try {
  if (file_.cancelled(stop)) return std::unexpected(Error::cancelled);
  if (frame_ != index_.frames.size()) {
    const auto pts = std::max(target_, video_time(info_.video, frame_));
    if (audio_finished() || pts <= audio_time(info_.format, sample_)) return video(pts, stop);
  }
  if (!audio_finished()) return audio(stop);
  if (file_.cancelled(stop)) return std::unexpected(Error::cancelled);
  return Sample{End{}};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

Result<Sample> Reader::audio(std::stop_token stop) {
  const auto& packet = index_.packets[packet_];
  const auto& f = info_.format;
  // A long packet can span many windows. Revisiting its header every 40 ms
  // evicts the current data. Only a successful slice of this same immutable
  // packet permits continuation; a seek or failed read requires a fresh check.
  if (!std::exchange(pcm_continuation_, false)) {
    const auto bytes_in_packet = (packet.end - packet.first) * f.channels * 2;
    if (auto ok = file_.verify(packet.offset - 8, tag("01wb"), bytes_in_packet, stop); !ok)
      return std::unexpected(ok.error());
  }
  const auto count = std::min(packet.end - sample_, f.sample_rate / 25);
  AudioBlock block{audio_time(f, sample_), std::vector<std::int16_t>(count * f.channels)};
  const auto at = packet.offset + Offset{sample_ - packet.first} * f.channels * 2;
  auto bytes = std::span(reinterpret_cast<Byte*>(block.pcm.data()), block.pcm.size() * 2);
  if (auto ok = file_.read(at, bytes, stop); !ok) return std::unexpected(ok.error());
  if constexpr (std::endian::native == std::endian::big)
    for (auto& value : block.pcm) value = std::byteswap(value);
  if (file_.cancelled(stop)) return std::unexpected(Error::cancelled);
  sample_ += count;
  if (sample_ == packet.end) ++packet_;
  else pcm_continuation_ = true;
  return Sample{std::move(block)};
}

Result<Sample> Reader::video(Time pts, std::stop_token stop) {
  VideoFrame frame{pts, video_time(info_.video, frame_ + 1) - pts, {}};
  const auto picture = index_.frames[frame_];
  const auto id = info_.mjpeg ? tag("00dc") : tag("00db");
  if (auto ok = file_.verify(picture.header, id, picture.size, stop); !ok)
    return std::unexpected(ok.error());
  const Offset offset = Offset{picture.header} + 8;
  const auto ok = info_.mjpeg ? jpeg(offset, picture.size, frame, stop) : dib(offset, frame, stop);
  if (file_.cancelled(stop)) return std::unexpected(Error::cancelled);
  if (!ok) return std::unexpected(ok.error());
  ++frame_;
  return Sample{std::move(frame)};
}

Result<void> Reader::jpeg(Offset offset, std::uint32_t size, VideoFrame& frame, std::stop_token stop) {
  std::vector<Byte> bytes(size);
  if (auto ok = file_.read(offset, bytes, stop); !ok) return ok;
  auto rgba = decode_jpeg_(bytes, info_.format, stop);
  if (!rgba) return std::unexpected(rgba.error());
  frame.rgba = std::move(*rgba);
  return {};
}

Result<void> Reader::dib(Offset offset, VideoFrame& frame, std::stop_token stop) {
  const auto& f = info_.format;
  frame.rgba.resize(f.width * f.height * 4);
  // Convert strips in source order, without a second frame-sized allocation.
  std::array<Byte, 65536> strip;
  const auto rows = static_cast<std::uint32_t>(strip.size() / info_.stride);
  for (std::uint32_t y = 0; y < f.height; y += rows) {
    const auto count = std::min(rows, f.height - y);
    const auto at = offset + y * info_.stride;
    auto bytes = std::span(strip).first(count * info_.stride);
    if (auto ok = file_.read(at, bytes, stop); !ok) return std::unexpected(ok.error());
    for (std::uint32_t row = 0; row < count; ++row) {
      const auto* src = strip.data() + row * info_.stride;
      const auto dest = info_.bottom_up ? f.height - 1 - (y + row) : y + row;
      auto* dst = frame.rgba.data() + dest * f.width * 4;
      for (std::uint32_t x = 0; x < f.width; ++x, src += info_.bytes, dst += 4) {
        dst[0] = src[2];
        dst[1] = src[1];
        dst[2] = src[0];
        dst[3] = 255;
      }
    }
  }
  return {};
}

} // namespace cgpui::media::avi
