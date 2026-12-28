#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <stop_token>
#include <variant>
#include <vector>

namespace cgpui::media {

using Time = std::chrono::microseconds;

enum class Error {
  unavailable, io, unsupported, corrupt, limit, cancelled, decode, seek
};

template <typename T>
using Result = std::expected<T, Error>;

struct Format {
  Time duration{};
  std::uint32_t sample_rate = 0, channels = 0; // zero for no audio
  std::uint32_t width = 0, height = 0; // zero for no video
  Time video_start{}; // Known leading gap before the first picture; zero if unspecified.
};

struct AudioBlock {
  Time pts{};
  std::vector<std::int16_t> pcm; // interleaved, native-endian, in Format
};

struct VideoFrame {
  Time pts{};
  Time duration{};
  std::vector<std::uint8_t> rgba; // top-down, opaque, tightly packed, in Format
};

struct End {};
using Sample = std::variant<AudioBlock, VideoFrame, End>;

// One dedicated worker creates, drives and releases the decoder. The stream
// format is immutable. next() yields individual timestamped samples, not a
// presentation clock. Callers must discard seek preroll and stale generations.
class Decoder {
 public:
  virtual ~Decoder() = default;
  [[nodiscard]] virtual Format format() const = 0;
  // True once no more audio can follow until seek(). Interleaved decoders
  // should report per-track EOS to keep the remaining video backpressured.
  // The default only relies on the combined End sample.
  [[nodiscard]] virtual bool audio_finished() const;
  [[nodiscard]] virtual bool video_finished() const;
  // Exact PTS, if known without reading ahead. Lets a bounded player
  // supply an initial gap without discarding the video before the PCM.
  [[nodiscard]] virtual std::optional<Time> next_audio_pts() const;
  [[nodiscard]] virtual Result<Sample> next(std::stop_token stop = {}) = 0;
  [[nodiscard]] virtual Result<void> seek(Time target, std::stop_token stop = {}) = 0;
};

} // namespace cgpui::media
