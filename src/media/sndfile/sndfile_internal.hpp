#pragma once

#include "cgpui/media/sndfile.hpp"

#if defined(__linux__) && __has_include(<sndfile.h>)
#define CGPUI_HAS_SNDFILE_HEADER
#include <sndfile.h>

namespace cgpui::media::sndfile {

class Reader final : public Decoder {
 public:
  Reader() = default;
  Reader(const Reader&) = delete;
  Reader& operator=(const Reader&) = delete;
  ~Reader() override;
  Result<void> start(const std::filesystem::path& path, std::stop_token stop);
  Format format() const override;
  bool audio_finished() const override;
  Result<Sample> next(std::stop_token stop) override;
  Result<void> seek(Time target, std::stop_token stop) override;

 private:
  bool load();
  Result<void> position(sf_count_t frame, std::stop_token stop);
  Result<void> read(AudioBlock& block, sf_count_t count);

  void* library_ = nullptr;
  decltype(&sf_open_fd) open_fd_ = nullptr;
  decltype(&sf_close) close_ = nullptr;
  decltype(&sf_seek) seek_ = nullptr;
  decltype(&sf_error) error_ = nullptr;
  decltype(&sf_readf_short) read_short_ = nullptr;
  decltype(&sf_readf_float) read_float_ = nullptr;
  int fd_ = -1;
  SNDFILE* file_ = nullptr;
  Format format_;
  sf_count_t frames_ = 0, cursor_ = 0;
  bool aligned_ = true, floating_ = false;
  std::vector<float> scratch_;
};

} // namespace cgpui::media::sndfile
#endif
