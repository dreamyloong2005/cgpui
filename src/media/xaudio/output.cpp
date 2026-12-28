#include "output_internal.hpp"

#include <cmath>
#include <mutex>
#include <utility>

namespace cgpui::media::xaudio {

Result<void> Output::open(Format format, const wchar_t* endpoint) {
  if ((format.channels != 1 && format.channels != 2) ||
      format.sample_rate < 8000 || format.sample_rate > 192000)
    return std::unexpected(Error::unsupported);
  wave_.wFormatTag = WAVE_FORMAT_PCM;
  wave_.nChannels = static_cast<WORD>(format.channels);
  wave_.nSamplesPerSec = format.sample_rate;
  wave_.wBitsPerSample = 16;
  wave_.nBlockAlign = static_cast<WORD>(2 * format.channels);
  wave_.nAvgBytesPerSec = format.sample_rate * wave_.nBlockAlign;
  if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return std::unexpected(Error::unavailable);
  com_ = true;
  {
    // The Windows SDK's inline XAudio2Create lazily populates shared
    // function pointers. Only worker initialization takes this lock.
    static std::mutex create_mutex;
    std::lock_guard guard(create_mutex);
    if (FAILED(XAudio2Create(&engine_))) return std::unexpected(Error::unavailable);
  }
  if (FAILED(engine_->RegisterForCallbacks(&callbacks_))) return std::unexpected(Error::unavailable);
  registered_ = true;
  // Only the default route may use Windows' automatic device migration.
  const UINT32 flags = endpoint ? XAUDIO2_NO_VIRTUAL_AUDIO_CLIENT : 0;
  if (FAILED(engine_->CreateMasteringVoice(&master_, XAUDIO2_DEFAULT_CHANNELS,
          XAUDIO2_DEFAULT_SAMPLERATE, flags, endpoint, nullptr, AudioCategory_Media)))
    return std::unexpected(Error::unavailable);
  return reset();
}

Output::~Output() {
  release_source();
  if (master_) master_->DestroyVoice();
  if (registered_) engine_->UnregisterForCallbacks(&callbacks_);
  engine_.Reset();
  if (com_) CoUninitialize();
}

void Output::release_source() {
  // DestroyVoice joins outstanding reads and callbacks. Neither Stop
  // nor FlushSourceBuffers alone would make every PCM slot reusable.
  if (voice_) std::exchange(voice_, nullptr)->DestroyVoice();
  for (auto& slot : slots_) {
    slot.held.store(false, std::memory_order_relaxed);
    std::vector<std::int16_t>().swap(slot.pcm);
  }
  submitted_ = 0;
  running_ = false;
}

Result<void> Output::reset() {
  release_source();
  if (callbacks_.failed.load() ||
      FAILED(engine_->CreateSourceVoice(&voice_, &wave_, 0, max_playback_rate, &callbacks_)))
    return std::unexpected(Error::unavailable);
  auto configured = gain(gain_);
  if (configured) configured = rate(rate_);
  if (!configured) release_source();
  return configured;
}

Result<void> Output::running(bool enabled) {
  if (!voice_ || callbacks_.failed.load()) return std::unexpected(Error::unavailable);
  if (running_ == enabled) return {};
  // Stop preserves the source buffers and SamplesPlayed for resume.
  if (FAILED(enabled ? voice_->Start() : voice_->Stop())) return std::unexpected(Error::unavailable);
  running_ = enabled;
  return {};
}

Result<void> Output::gain(float volume) {
  if (!std::isfinite(volume) || volume < 0 || volume > 1) return std::unexpected(Error::unsupported);
  if (!voice_ || callbacks_.failed.load() || FAILED(voice_->SetVolume(volume)))
    return std::unexpected(Error::unavailable);
  gain_ = volume;
  return {};
}

bool Output::supports_rate() const { return true; }

Result<void> Output::rate(float multiplier) {
  if (!std::isfinite(multiplier) || multiplier < min_playback_rate ||
      multiplier > max_playback_rate) return std::unexpected(Error::unsupported);
  if (!voice_ || callbacks_.failed.load() || FAILED(voice_->SetFrequencyRatio(multiplier)))
    return std::unexpected(Error::unavailable);
  rate_ = multiplier;
  return {};
}

} // namespace cgpui::media::xaudio

namespace cgpui::media {

Result<std::unique_ptr<AudioOutput>> open_xaudio(Format format) try {
  auto device = std::make_unique<xaudio::Output>();
  if (auto ok = device->open(format, nullptr); !ok) return std::unexpected(ok.error());
  return device;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
