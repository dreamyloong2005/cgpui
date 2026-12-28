#include "output_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::media::coreaudio {

Result<void> Output::open(Format format, AudioDeviceID device) {
  if (format.channels < 1 || format.channels > 2 || format.sample_rate < 8000 || format.sample_rate > 192000)
    return std::unexpected(Error::unsupported);
  const AudioComponentDescription description{
      kAudioUnitType_Output, kAudioUnitSubType_HALOutput, kAudioUnitManufacturer_Apple, 0, 0};
  const auto component = AudioComponentFindNext(nullptr, &description);
  if (!component || AudioComponentInstanceNew(component, &unit_) != noErr || !unit_)
    return std::unexpected(Error::unavailable);
  // AUHAL defaults to output on bus 0 and no input. Never enable capture
  // or change a system default, device format, volume or channel layout.
  device_ = device;
  if (AudioUnitSetProperty(unit_, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global,
                           0, &device_, sizeof(device_)) != noErr)
    return std::unexpected(Error::unavailable);
  AudioStreamBasicDescription sink{};
  UInt32 bytes = sizeof(sink);
  if (AudioUnitGetProperty(unit_, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output,
                           0, &sink, &bytes) != noErr || bytes != sizeof(sink) || !sink.mChannelsPerFrame)
    return std::unexpected(Error::unavailable);
  if (!std::isfinite(sink.mSampleRate) || sink.mSampleRate < 8000 || sink.mSampleRate > 384000 ||
      sink.mSampleRate != std::trunc(sink.mSampleRate)) return std::unexpected(Error::unsupported);
  channels_ = std::min<UInt32>(sink.mChannelsPerFrame, 2);
  rate_ = static_cast<UInt32>(sink.mSampleRate);
  if (auto ok = pcm_.configure(format, rate_); !ok) return ok;
  // AUHAL does not resample. Ask for non-interleaved floats at the
  // hardware rate; the PCM ring accounts in *source* frames.
  const AudioStreamBasicDescription client{
      sink.mSampleRate, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved,
      sizeof(Float32), 1, sizeof(Float32), channels_, 32, 0};
  const AURenderCallbackStruct render{callback, this};
  if (AudioUnitSetProperty(unit_, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input,
                           0, &client, sizeof(client)) != noErr ||
      AudioUnitSetProperty(unit_, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input,
                           0, &render, sizeof(render)) != noErr ||
      AudioUnitInitialize(unit_) != noErr) return std::unexpected(Error::unavailable);
  initialized_ = true;
  if (!connected()) return std::unexpected(Error::unavailable);
  return {};
}

Output::~Output() {
  // Dispose the HAL instance before the callback context or its PCM
  // storage can be destroyed, including after a failed start/stop.
  if (!unit_) return;
  if (initialized_) {
    AudioOutputUnitStop(unit_);
    AudioUnitUninitialize(unit_);
  }
  AudioComponentInstanceDispose(unit_);
}

OSStatus Output::callback(void* context, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32 bus,
                          UInt32 frames, AudioBufferList* buffers) noexcept {
  static_assert(std::atomic<bool>::is_always_lock_free);
  auto& output = *static_cast<Output*>(context);
  const auto fail = [&]() {
    output.failed_.store(true, std::memory_order_relaxed);
    return kAudio_ParamError;
  };
  if (!frames) return noErr;
  if (bus || !buffers || buffers->mNumberBuffers != output.channels_) return fail();
  for (UInt32 i = 0; i < buffers->mNumberBuffers; ++i) {
    const auto& plane = buffers->mBuffers[i];
    if (!plane.mData || plane.mNumberChannels != 1 || plane.mDataByteSize / sizeof(Float32) < frames)
      return fail();
  }
  if (output.rendering_.test_and_set(std::memory_order_acquire)) return fail();
  auto* left = static_cast<Float32*>(buffers->mBuffers[0].mData);
  auto* right = output.channels_ == 2 ? static_cast<Float32*>(buffers->mBuffers[1].mData) : nullptr;
  output.pcm_.render(left, right, frames);
  output.rendering_.clear(std::memory_order_release);
  return noErr;
}

} // namespace cgpui::media::coreaudio
