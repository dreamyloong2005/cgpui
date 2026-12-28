#pragma once

#include "cgpui/media/audiofile.hpp"

#include <AudioToolbox/AudioToolbox.h>

namespace cgpui::media::audiofile {

class Reader final : public Decoder {
 public:
  Reader() = default;
  Reader(const Reader&) = delete;
  Reader& operator=(const Reader&) = delete;
  ~Reader() override;

  Result<void> start(const std::filesystem::path& path, std::stop_token stop);
  Format format() const override;
  bool audio_finished() const override;
  bool video_finished() const override;
  std::optional<Time> next_audio_pts() const override;
  Result<void> seek(Time target, std::stop_token stop) override;
  Result<Sample> next(std::stop_token stop) override;

 private:
  Result<void> configure(std::uint64_t size);
  Result<void> position(SInt64 frame, std::stop_token stop);
  bool at(SInt64 frame) const;

  ExtAudioFileRef file_ = nullptr;
  Format format_;
  SInt64 frames_ = 0, cursor_ = 0;
  bool aligned_ = false;
};

} // namespace cgpui::media::audiofile
