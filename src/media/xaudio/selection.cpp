#include "device_access_internal.hpp"
#include "output_internal.hpp"

namespace cgpui::media {

Result<std::unique_ptr<AudioOutput>> open_xaudio_device(Format format, std::string_view id) try {
  if (id.empty() || id.size() > output_device_id_limit || id.contains('\0'))
    return std::unexpected(Error::unsupported);
  std::array<wchar_t, output_device_id_limit + 1> wide{};
  if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, id.data(), static_cast<int>(id.size()),
                           wide.data(), static_cast<int>(output_device_id_limit)))
    return std::unexpected(Error::unsupported);

  // Reject aliases, capture devices and stale selections. A race with
  // removal after this check still fails the named CreateMasteringVoice.
  xaudio::DeviceAccess access;
  Microsoft::WRL::ComPtr<IMMDevice> device;
  Microsoft::WRL::ComPtr<IMMEndpoint> endpoint;
  EDataFlow flow{};
  DWORD state{};
  if (!access.devices || FAILED(access.devices->GetDevice(wide.data(), &device)) || !device ||
      FAILED(device->GetState(&state)) || state != DEVICE_STATE_ACTIVE ||
      FAILED(device.As(&endpoint)) || !endpoint || FAILED(endpoint->GetDataFlow(&flow)) || flow != eRender)
    return std::unexpected(Error::unavailable);
  auto actual = xaudio::device_id(*device.Get());
  if (!actual || *actual != id) return std::unexpected(Error::unavailable);

  auto output = std::make_unique<xaudio::Output>();
  if (auto ok = output->open(format, wide.data()); !ok) return std::unexpected(ok.error());
  return output;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
