#include "output_internal.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace cgpui::media::xaudio {

void STDMETHODCALLTYPE Callbacks::OnProcessingPassStart() {}
void STDMETHODCALLTYPE Callbacks::OnProcessingPassEnd() {}
void STDMETHODCALLTYPE Callbacks::OnCriticalError(HRESULT) { failed.store(true); }
void STDMETHODCALLTYPE Callbacks::OnVoiceProcessingPassStart(UINT32) {}
void STDMETHODCALLTYPE Callbacks::OnVoiceProcessingPassEnd() {}
void STDMETHODCALLTYPE Callbacks::OnStreamEnd() {}
void STDMETHODCALLTYPE Callbacks::OnBufferStart(void*) {}
void STDMETHODCALLTYPE Callbacks::OnLoopEnd(void*) {}
void STDMETHODCALLTYPE Callbacks::OnVoiceError(void*, HRESULT) { failed.store(true); }

void STDMETHODCALLTYPE Callbacks::OnBufferEnd(void* context) {
  static_cast<Slot*>(context)->held.store(false, std::memory_order_release);
}

Result<void> Output::submit(std::vector<std::int16_t> pcm) try {
  if (!voice_ || callbacks_.failed.load()) return std::unexpected(Error::unavailable);
  if (pcm.empty() || pcm.size() % wave_.nChannels) return std::unexpected(Error::unsupported);
  constexpr auto max_samples = output_block_bytes / sizeof(std::int16_t);
  const auto frames = pcm.size() / wave_.nChannels;
  if (pcm.size() > max_samples || frames > std::numeric_limits<std::uint64_t>::max() - submitted_)
    return std::unexpected(Error::limit);
  const auto free = std::ranges::find_if(slots_, [](const Slot& slot) {
    return !slot.held.load(std::memory_order_acquire);
  });
  if (free == slots_.end()) return std::unexpected(Error::limit);
  // Do not retain arbitrarily large reserved capacity on a short packet.
  if (pcm.capacity() > max_samples) std::vector<std::int16_t>(pcm).swap(pcm);
  free->pcm = std::move(pcm);
  XAUDIO2_BUFFER buffer{};
  buffer.AudioBytes = static_cast<UINT32>(free->pcm.size() * sizeof(std::int16_t));
  buffer.pAudioData = reinterpret_cast<const BYTE*>(free->pcm.data());
  buffer.pContext = &*free;
  // Publish before SubmitSourceBuffer: a running voice can consume a tiny
  // buffer before Submit returns. Only the worker ever changes the vector.
  free->held.store(true, std::memory_order_release);
  if (FAILED(voice_->SubmitSourceBuffer(&buffer))) {
    free->held.store(false);
    return std::unexpected(Error::unavailable);
  }
  submitted_ += frames;
  return {};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

Result<OutputStatus> Output::status() {
  if (!voice_ || callbacks_.failed.load()) return std::unexpected(Error::unavailable);
  XAUDIO2_VOICE_STATE state{};
  voice_->GetState(&state);
  // Never advertise a free slot until the corresponding callback has
  // released it. No new submissions can race this worker's snapshot.
  const auto held = std::ranges::count_if(slots_, [](const Slot& slot) {
    return slot.held.load(std::memory_order_acquire);
  });
  if (callbacks_.failed.load() || state.SamplesPlayed > submitted_)
    return std::unexpected(Error::unavailable);
  return OutputStatus{state.SamplesPlayed, submitted_,
                      std::max<std::size_t>(state.BuffersQueued, static_cast<std::size_t>(held))};
}

} // namespace cgpui::media::xaudio
