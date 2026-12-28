#include "device_access_internal.hpp"

#include <algorithm>
#include <utility>

// Materialize the SDK property key in this object; no extra import library.
#include <initguid.h>
#include <propkeydef.h>
#include <functiondiscoverykeys_devpkey.h>

namespace cgpui::media {
namespace {
using Microsoft::WRL::ComPtr;

struct Property {
  PROPVARIANT value{};
  ~Property() { PropVariantClear(&value); }
};

std::string label(IMMDevice& device, const std::string& id) {
  ComPtr<IPropertyStore> store;
  Property name;
  if (SUCCEEDED(device.OpenPropertyStore(STGM_READ, &store)) && store &&
      SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName, &name.value)) && name.value.vt == VT_LPWSTR) {
    if (auto text = xaudio::device_text(name.value.pwszVal)) return std::move(*text);
  }
  return id;
}
} // namespace

Result<std::vector<OutputDevice>> xaudio_devices() try {
  xaudio::DeviceAccess access;
  ComPtr<IMMDeviceCollection> endpoints;
  UINT count = 0;
  if (!access.devices ||
      FAILED(access.devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &endpoints)) ||
      !endpoints || FAILED(endpoints->GetCount(&count)))
    return std::unexpected(Error::unavailable);
  if (count > output_device_limit) return std::unexpected(Error::limit);
  std::vector<OutputDevice> result;
  result.reserve(count);
  for (UINT i = 0; i < count; ++i) {
    ComPtr<IMMDevice> endpoint;
    if (FAILED(endpoints->Item(i, &endpoint)) || !endpoint) return std::unexpected(Error::unavailable);
    auto id = xaudio::device_id(*endpoint.Get());
    if (!id) return std::unexpected(id.error());
    if (std::ranges::find(result, *id, &OutputDevice::id) != result.end())
      return std::unexpected(Error::unavailable);
    auto name = label(*endpoint.Get(), *id);
    result.push_back({std::move(*id), std::move(name)});
  }
  return result;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
