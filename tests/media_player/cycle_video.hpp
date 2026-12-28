#pragma once

#include "cgpui/media/mf.hpp"

#include <array>
#include <iostream>
#include <memory>
#include <utility>

namespace cycle_video {

struct Observation {
  std::size_t decoded = 0, peak_bytes = 0;
  std::weak_ptr<const cgpui::media::VideoFrame> displayed;

  bool report(int iteration, bool session) {
    if (!decoded || !peak_bytes) return false;
    std::cout << "media.cycle_video joined=" << iteration << " decoded_video=" << decoded
              << " peak_video_bytes=" << peak_bytes;
    // The session's metric covers pending frames, not the displayed one.
    // Check the latter only after the snapshot and session are both gone.
    if (session) {
      const bool released = displayed.expired();
      displayed.reset();
      std::cout << " frame_released=" << released << '\n';
      return released;
    }
    std::cout << '\n';
    return true;
  }
};

// Both controls read the same initial ~200 ms without an output. Keep the
// first five RGBA buffers alive only in decode-held, with no extra copies.
inline bool decode(const std::filesystem::path& file, bool hold, Observation& result) {
  using namespace cgpui::media;
  auto decoder = open_mf(file);
  if (!decoder || !*decoder) return false;
  const auto format = (*decoder)->format();
  if (format.channels != 2 || format.sample_rate != 48000 || format.width != 320 || format.height != 180)
    return false;
  std::array<VideoFrame, 5> held{};
  std::size_t retained = 0, pcm = 0;
  for (int i = 0; i < 64; ++i) {
    auto sample = (*decoder)->next();
    if (!sample) return false;
    if (const auto* block = std::get_if<AudioBlock>(&*sample)) {
      pcm += block->pcm.size() / 2;
    } else if (auto* frame = std::get_if<VideoFrame>(&*sample)) {
      if (frame->rgba.size() != 320 * 180 * 4) return false;
      const auto bytes = frame->rgba.capacity();
      if (retained + bytes > result.peak_bytes) result.peak_bytes = retained + bytes;
      if (hold && result.decoded < held.size()) {
        retained += bytes;
        held[result.decoded] = std::move(*frame);
      }
      ++result.decoded;
    } else return false;
    if (result.decoded >= held.size() && pcm >= 9504) return true;
  }
  return false;
}

} // namespace cycle_video
