#pragma once

#include "cgpui/media/decoder.hpp"

namespace lab::media::probe {

// A flat six-second video frame for testing overlays without audio hardware.
class Still final : public cgpui::media::Decoder {
 public:
  cgpui::media::Format format() const override { return {std::chrono::seconds(6), 0, 0, 1, 1}; }
  cgpui::media::Result<void> seek(cgpui::media::Time at, std::stop_token) override {
    start_ = at;
    sent_ = false;
    return {};
  }
  cgpui::media::Result<cgpui::media::Sample> next(std::stop_token) override {
    using namespace cgpui::media;
    if (sent_ || start_ >= format().duration) return End{};
    sent_ = true;
    return VideoFrame{start_, format().duration - start_, {32, 64, 96, 255}};
  }

 private:
  cgpui::media::Time start_{};
  bool sent_ = false;
};

} // namespace lab::media::probe
