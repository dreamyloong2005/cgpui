#include "output_internal.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <array>

namespace cgpui::media::coreaudio {
namespace {

bool property(AudioObjectID object, AudioObjectPropertySelector selector, auto& value,
              UInt32 qualifier_size = 0, const void* qualifier = nullptr) {
  const AudioObjectPropertyAddress address{selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  UInt32 size = sizeof(value);
  return AudioObjectGetPropertyData(object, &address, qualifier_size, qualifier, &size, &value) == noErr &&
         size == sizeof(value);
}

bool matches(AudioDeviceID device, std::string_view id) {
  CFStringRef actual = nullptr;
  if (!property(device, kAudioDevicePropertyDeviceUID, actual) || !actual) return false;
  std::array<UInt8, output_device_id_limit> data{};
  CFIndex bytes = 0;
  const auto range = CFRangeMake(0, CFStringGetLength(actual));
  const auto converted = CFStringGetBytes(actual, range, kCFStringEncodingUTF8, 0, false,
                                           data.data(), data.size(), &bytes);
  CFRelease(actual);
  return converted == range.length &&
         std::string_view(reinterpret_cast<const char*>(data.data()), static_cast<std::size_t>(bytes)) == id;
}

Result<std::unique_ptr<AudioOutput>> create(Format format, AudioDeviceID device, std::string_view id) try {
  if (device == kAudioObjectUnknown || (!id.empty() && !matches(device, id)))
    return std::unexpected(Error::unavailable);
  auto output = std::make_unique<Output>();
  if (auto ok = output->open(format, device); !ok) return std::unexpected(ok.error());
  if (!id.empty() && !matches(device, id)) return std::unexpected(Error::unavailable);
  return output;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace

bool Output::connected() const {
  UInt32 alive = 0;
  AudioDeviceID current = kAudioObjectUnknown;
  UInt32 size = sizeof(current);
  Float64 rate = 0;
  return property(device_, kAudioDevicePropertyDeviceIsAlive, alive) && alive &&
         property(device_, kAudioDevicePropertyNominalSampleRate, rate) && rate == rate_ &&
         AudioUnitGetProperty(unit_, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global,
                              0, &current, &size) == noErr && size == sizeof(current) && current == device_;
}

} // namespace cgpui::media::coreaudio

namespace cgpui::media {

Result<std::unique_ptr<AudioOutput>> open_coreaudio(Format format) {
  AudioDeviceID device = kAudioObjectUnknown;
  if (!coreaudio::property(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, device))
    return std::unexpected(Error::unavailable);
  return coreaudio::create(format, device, {});
}

Result<std::unique_ptr<AudioOutput>> open_coreaudio_device(Format format, std::string_view id) {
  if (id.empty() || id.size() > output_device_id_limit || id.contains('\0'))
    return std::unexpected(Error::unsupported);
  const auto uid = CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(id.data()),
                                          static_cast<CFIndex>(id.size()), kCFStringEncodingUTF8, false);
  if (!uid) return std::unexpected(Error::unsupported);
  AudioDeviceID device = kAudioObjectUnknown;
  const auto found = coreaudio::property(kAudioObjectSystemObject, kAudioHardwarePropertyTranslateUIDToDevice,
                                        device, sizeof(uid), &uid);
  CFRelease(uid);
  if (!found) return std::unexpected(Error::unavailable);
  return coreaudio::create(format, device, id);
}

} // namespace cgpui::media
