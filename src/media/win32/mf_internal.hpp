#pragma once

#include "cgpui/media/mf.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

namespace cgpui::media::mf {

using Microsoft::WRL::ComPtr;
constexpr DWORD absent = MF_SOURCE_READER_INVALID_STREAM_INDEX;
constexpr DWORD pcm_limit = 1024 * 1024;
constexpr DWORD frame_limit = 64 * 1024 * 1024;

struct Layout {
  DWORD bytes = 0;
  LONG stride = 0;
  Time period{};
};

class Reader final : public Decoder {
 public:
  Reader() = default;
  Reader(const Reader&) = delete;
  Reader& operator=(const Reader&) = delete;
  ~Reader() override;
  Result<void> start(const std::filesystem::path& file, std::stop_token stop);
  Format format() const override;
  bool audio_finished() const override;
  bool video_finished() const override;
  Result<Sample> next(std::stop_token stop) override;
  Result<void> seek(Time target, std::stop_token stop) override;

 private:
  Result<void> configure(std::stop_token stop);
  Result<void> describe(DWORD stream, bool changed);
  Result<Sample> audio_block(IMFSample& sample, Time pts);
  Result<Sample> video_frame(IMFSample& sample, Time pts, std::stop_token stop);
  bool com_ = false, mf_ = false;
  ComPtr<IMFSourceReader> source_;
  Format format_;
  DWORD audio_ = absent, video_ = absent;
  bool audio_done_ = true, video_done_ = true;
  Layout layout_;
  Time target_{};
};

} // namespace cgpui::media::mf
