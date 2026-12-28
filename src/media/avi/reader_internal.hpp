#pragma once

#include "../avi_mjpeg_internal.hpp"
#include "riff_internal.hpp"

namespace cgpui::media::avi {

struct Track {
  int stream = -1;
  std::uint32_t start = 0, length = 0, scale = 0, rate = 0;
};

struct Description {
  Format format;
  Track video, audio;
  std::uint32_t bytes = 0, stride = 0;
  bool bottom_up = false;
  bool mjpeg = false;
};

// A non-empty chunk's 8-byte header starts below 2^32 even in a
// UINT32_MAX-byte RIFF form. Its payload offset may need 33 bits.
struct Picture {
  std::uint32_t header, size;
};
static_assert(sizeof(Picture) == sizeof(Offset));

struct Packet {
  Offset offset;
  std::uint32_t first, end; // Absolute PCM frame numbers, half-open.
};

struct Index {
  std::vector<Picture> frames;
  std::vector<Packet> packets;
};

Result<Description> describe(File& file, Range header, std::stop_token stop);
Result<Index> index_movie(File& file, Description& info, Range movie, std::stop_token stop);
Time video_time(const Track& video, std::size_t frame);
Time audio_time(const Format& format, std::uint32_t frame);

class Reader : public Decoder {
 public:
  Reader() = default;
  Reader(const Reader&) = delete;
  Reader& operator=(const Reader&) = delete;
  Result<void> open(std::unique_ptr<IndexedSource> source, std::stop_token stop, DecodeJpeg jpeg);
  Format format() const override;
  bool audio_finished() const override;
  bool video_finished() const override;
  std::optional<Time> next_audio_pts() const override;
  Result<void> seek(Time target, std::stop_token stop) override;
  Result<Sample> next(std::stop_token stop) override;

 protected:
  Result<void> open(LocalSource& input, Offset end, std::stop_token stop, DecodeJpeg jpeg);

 private:
  Result<void> initialize(Result<Range> root, std::stop_token stop, DecodeJpeg jpeg);
  Result<Sample> video(Time pts, std::stop_token stop);
  Result<void> dib(Offset offset, VideoFrame& frame, std::stop_token stop);
  Result<void> jpeg(Offset offset, std::uint32_t size, VideoFrame& frame, std::stop_token stop);
  Result<Sample> audio(std::stop_token stop);

  File file_;
  DecodeJpeg decode_jpeg_ = nullptr;
  Description info_;
  Index index_;
  Time target_{};
  std::size_t frame_ = 0, packet_ = 0;
  std::uint32_t sample_ = 0;
  bool pcm_continuation_ = false;
};

} // namespace cgpui::media::avi
