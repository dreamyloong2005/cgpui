#include "device_access_internal.hpp"

namespace cgpui::media::xaudio {

DeviceAccess::DeviceAccess() {
  initialized_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
  if (!initialized_) return;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(devices.GetAddressOf()))))
    devices.Reset();
}

DeviceAccess::~DeviceAccess() {
  devices.Reset();
  if (initialized_) CoUninitialize(); // Includes S_FALSE on an existing MTA.
}

Result<std::string> device_text(const wchar_t* text) {
  if (!text || !*text) return std::unexpected(Error::unavailable);
  std::size_t units = 0;
  while (units < output_device_id_limit && text[units]) ++units;
  if (text[units]) return std::unexpected(Error::limit);
  const auto length = static_cast<int>(units);
  const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length, nullptr, 0, nullptr, nullptr);
  if (bytes <= 0) return std::unexpected(Error::unavailable);
  if (static_cast<std::size_t>(bytes) > output_device_id_limit) return std::unexpected(Error::limit);
  std::string utf8(static_cast<std::size_t>(bytes), '\0');
  if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length, utf8.data(), bytes, nullptr, nullptr) != bytes)
    return std::unexpected(Error::unavailable);
  return utf8;
}

Result<std::string> device_id(IMMDevice& device) {
  PWSTR raw = nullptr;
  const auto hr = device.GetId(&raw);
  std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> id(raw, &CoTaskMemFree);
  if (FAILED(hr)) return std::unexpected(Error::unavailable);
  return device_text(id.get());
}

} // namespace cgpui::media::xaudio
