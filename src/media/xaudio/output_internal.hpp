#pragma once

#include "cgpui/media/xaudio.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xaudio2.h>
#include <wrl/client.h>

#include <array>
#include <atomic>

namespace cgpui::media::xaudio {

// No allocation, locking, or calls back to the application on engine threads.
static_assert(std::atomic<bool>::is_always_lock_free);
struct Slot {
  std::vector<std::int16_t> pcm;
  std::atomic<bool> held{false};
};

struct Callbacks final : IXAudio2EngineCallback, IXAudio2VoiceCallback {
  std::atomic<bool> failed{false};
  void STDMETHODCALLTYPE OnProcessingPassStart() override;
  void STDMETHODCALLTYPE OnProcessingPassEnd() override;
  void STDMETHODCALLTYPE OnCriticalError(HRESULT) override;
  void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override;
  void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override;
  void STDMETHODCALLTYPE OnStreamEnd() override;
  void STDMETHODCALLTYPE OnBufferStart(void*) override;
  void STDMETHODCALLTYPE OnBufferEnd(void*) override;
  void STDMETHODCALLTYPE OnLoopEnd(void*) override;
  void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT) override;
};

class Output final : public AudioOutput {
 public:
  Output() = default;
  ~Output() override;
  Result<void> open(Format format, const wchar_t* endpoint);
  Result<void> reset() override;
  Result<void> submit(std::vector<std::int16_t> pcm) override;
  Result<void> running(bool enabled) override;
  Result<void> gain(float volume) override;
  bool supports_rate() const override;
  Result<void> rate(float multiplier) override;
  Result<OutputStatus> status() override;

 private:
  void release_source();
  Callbacks callbacks_;
  std::array<Slot, output_slots> slots_{};
  Microsoft::WRL::ComPtr<IXAudio2> engine_;
  IXAudio2MasteringVoice* master_ = nullptr;
  IXAudio2SourceVoice* voice_ = nullptr;
  WAVEFORMATEX wave_{};
  bool com_ = false, registered_ = false, running_ = false;
  float gain_ = 1, rate_ = 1;
  std::uint64_t submitted_ = 0;
};

} // namespace cgpui::media::xaudio
