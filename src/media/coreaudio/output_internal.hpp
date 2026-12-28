#pragma once

#include "cgpui/media/coreaudio.hpp"
#include "pcm_internal.hpp"
#include "progress_internal.hpp"

#include <AudioUnit/AudioUnit.h>
#include <CoreAudio/CoreAudio.h>

namespace cgpui::media::coreaudio {

class Output final : public AudioOutput {
 public:
  ~Output() override;
  [[nodiscard]] Result<void> open(Format format, AudioDeviceID device);
  [[nodiscard]] Result<void> reset() override;
  [[nodiscard]] Result<void> submit(std::vector<std::int16_t> pcm) override;
  [[nodiscard]] Result<void> running(bool enabled) override;
  [[nodiscard]] Result<void> gain(float volume) override;
  [[nodiscard]] bool supports_rate() const override;
  [[nodiscard]] Result<void> rate(float multiplier) override;
  [[nodiscard]] Result<OutputStatus> status() override;

 private:
  static OSStatus callback(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32,
                           UInt32, AudioBufferList*) noexcept;
  [[nodiscard]] bool connected() const;
  AudioUnit unit_ = nullptr;
  AudioDeviceID device_ = kAudioObjectUnknown;
  UInt32 channels_ = 0, rate_ = 0;
  bool initialized_ = false, running_ = false;
  std::atomic<bool> failed_{false};
  std::atomic_flag rendering_{};
  Pcm pcm_;
  using Clock = std::chrono::steady_clock;
  Clock::time_point check_at_{};
  Progress progress_;
};

} // namespace cgpui::media::coreaudio
