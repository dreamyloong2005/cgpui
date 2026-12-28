#include "cgpui/media/coreaudio_devices.hpp"

#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <type_traits>
#include <utility>

namespace cgpui::media {
namespace {

constexpr AudioObjectPropertyAddress global(AudioObjectPropertySelector selector) {
  return {selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
}

Result<std::vector<AudioDeviceID>> hardware() {
  constexpr auto devices = global(kAudioHardwarePropertyDevices);
  UInt32 size = 0;
  if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &devices, 0, nullptr, &size) != noErr)
    return std::unexpected(Error::unavailable);
  // Bound the hardware list separately: it also contains input-only devices.
  if (size > 4096 * sizeof(AudioDeviceID)) return std::unexpected(Error::limit);
  if (size % sizeof(AudioDeviceID)) return std::unexpected(Error::corrupt);
  std::vector<AudioDeviceID> ids(size / sizeof(AudioDeviceID));
  if (size && (AudioObjectGetPropertyData(kAudioObjectSystemObject, &devices, 0, nullptr, &size, ids.data()) != noErr ||
               size != ids.size() * sizeof(AudioDeviceID)))
    return std::unexpected(Error::unavailable); // List changed during enumeration.
  return ids;
}

Result<bool> has_output(AudioDeviceID device) {
  constexpr auto alive = global(kAudioDevicePropertyDeviceIsAlive);
  UInt32 value = 0, size = sizeof(value);
  if (AudioObjectGetPropertyData(device, &alive, 0, nullptr, &size, &value) != noErr || size != sizeof(value))
    return std::unexpected(Error::unavailable);
  if (!value) return false;
  constexpr AudioObjectPropertyAddress config{kAudioDevicePropertyStreamConfiguration,
                                             kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMain};
  if (!AudioObjectHasProperty(device, &config)) return false;
  if (AudioObjectGetPropertyDataSize(device, &config, 0, nullptr, &size) != noErr)
    return std::unexpected(Error::unavailable);
  if (!size) return false;
  if (size > 1024 * 1024) return std::unexpected(Error::limit);
  std::vector<std::byte> data(size);
  if (AudioObjectGetPropertyData(device, &config, 0, nullptr, &size, data.data()) != noErr || size != data.size())
    return std::unexpected(Error::unavailable);

  // The HAL returns a variable-length AudioBufferList, not necessarily
  // sizeof(AudioBufferList). Validate the tail before inspecting any buffer.
  constexpr auto start = offsetof(AudioBufferList, mBuffers);
  UInt32 count = 0;
  if (size < sizeof(count)) return std::unexpected(Error::corrupt);
  std::memcpy(&count, data.data(), sizeof(count));
  if (!count) return false;
  if (size < start || count > (size - start) / sizeof(AudioBuffer)) return std::unexpected(Error::corrupt);
  for (UInt32 i = 0; i < count; ++i) {
    AudioBuffer buffer;
    std::memcpy(&buffer, data.data() + start + i * sizeof(buffer), sizeof(buffer));
    if (buffer.mNumberChannels) return true;
  }
  return false;
}

Result<std::string> text(AudioDeviceID device, AudioObjectPropertySelector selector, CFIndex limit) {
  const auto address = global(selector);
  CFStringRef value = nullptr;
  UInt32 size = sizeof(value);
  if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &value) != noErr)
    return std::unexpected(Error::unavailable);
  if (size != sizeof(value) || !value) return std::unexpected(Error::corrupt);
  // HAL string properties transfer one CF reference to their caller.
  const std::unique_ptr<std::remove_pointer_t<CFStringRef>, decltype(&CFRelease)> held(value, &CFRelease);
  if (CFGetTypeID(value) != CFStringGetTypeID()) return std::unexpected(Error::corrupt);
  const auto range = CFRangeMake(0, CFStringGetLength(value));
  if (range.length > limit) return std::unexpected(Error::limit);
  CFIndex bytes = 0;
  if (CFStringGetBytes(value, range, kCFStringEncodingUTF8, 0, false, nullptr, 0, &bytes) != range.length)
    return std::unexpected(Error::corrupt);
  if (bytes > limit) return std::unexpected(Error::limit);
  std::string utf8(static_cast<std::size_t>(bytes), '\0');
  if (CFStringGetBytes(value, range, kCFStringEncodingUTF8, 0, false,
                       reinterpret_cast<UInt8*>(utf8.data()), bytes, nullptr) != range.length || utf8.contains('\0'))
    return std::unexpected(Error::corrupt);
  return utf8;
}
} // namespace

Result<std::vector<OutputDevice>> coreaudio_devices() try {
  const auto devices = hardware();
  if (!devices) return std::unexpected(devices.error());
  std::vector<OutputDevice> outputs;
  for (const auto device : *devices) {
    const auto output = has_output(device);
    if (!output) return std::unexpected(output.error());
    if (!*output) continue;
    if (outputs.size() == output_device_limit) return std::unexpected(Error::limit);
    auto id = text(device, kAudioDevicePropertyDeviceUID, output_device_id_limit);
    if (!id) return std::unexpected(id.error());
    if (id->empty() || std::ranges::find(outputs, *id, &OutputDevice::id) != outputs.end())
      return std::unexpected(Error::corrupt);
    auto label = text(device, kAudioObjectPropertyName, 4096);
    if (!label) return std::unexpected(label.error());
    if (label->empty()) *label = *id;
    outputs.push_back({std::move(*id), std::move(*label)});
  }
  return outputs;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
