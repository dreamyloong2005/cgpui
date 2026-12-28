#pragma once

#include "cgpui/media/xaudio.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <string>

namespace cgpui::media::xaudio {

// Enumeration and explicit selection are independent of default playback.
// Release every endpoint interface before leaving this thread's apartment.
struct DeviceAccess {
  DeviceAccess();
  ~DeviceAccess();
  DeviceAccess(const DeviceAccess&) = delete;
  DeviceAccess& operator=(const DeviceAccess&) = delete;
  Microsoft::WRL::ComPtr<IMMDeviceEnumerator> devices;

 private:
  bool initialized_ = false;
};

Result<std::string> device_text(const wchar_t* text);
Result<std::string> device_id(IMMDevice& device);

} // namespace cgpui::media::xaudio
