#include "video_memory.hpp"

#ifdef _WIN32
#include <iostream>
#include <windows.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#endif

namespace lab::scene3d::probe {

#ifdef _WIN32
namespace {
void print_segment(IDXGIAdapter3& adapter, DXGI_MEMORY_SEGMENT_GROUP group, std::string_view name) {
  DXGI_QUERY_VIDEO_MEMORY_INFO info{};
  const auto result = adapter.QueryVideoMemoryInfo(0, group, &info);
  if (FAILED(result)) {
    std::cout << ' ' << name << "=unavailable " << name << "_hresult=" << result;
    return;
  }
  std::cout << ' ' << name << "_usage_bytes=" << info.CurrentUsage
            << ' ' << name << "_budget_bytes=" << info.Budget;
}
} // namespace

bool print_video_memory(std::string_view stage, unsigned cycle,
                        std::optional<std::uint64_t> adapter_luid) {
  std::cout << "scene3d.dxgi stage=" << stage << " cycle=" << cycle << " node=0";
  if (!adapter_luid) {
    std::cout << " sample=unavailable reason=missing_luid" << std::endl;
    return bool(std::cout);
  }

  std::cout << " luid=" << *adapter_luid;
  const LUID luid{static_cast<DWORD>(*adapter_luid), static_cast<LONG>(*adapter_luid >> 32)};
  Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
  Microsoft::WRL::ComPtr<IDXGIAdapter3> adapter;
  auto result = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
  if (SUCCEEDED(result)) result = factory->EnumAdapterByLuid(luid, IID_PPV_ARGS(&adapter));
  if (FAILED(result)) {
    std::cout << " sample=unavailable reason=adapter_lookup hresult=" << result;
  } else {
    // Report each segment independently: a missing segment is not zero usage.
    print_segment(*adapter.Get(), DXGI_MEMORY_SEGMENT_GROUP_LOCAL, "local");
    print_segment(*adapter.Get(), DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, "non_local");
  }
  std::cout << std::endl;
  return bool(std::cout);
}
#else
bool print_video_memory(std::string_view, unsigned, std::optional<std::uint64_t>) {
  return true;
}
#endif

} // namespace lab::scene3d::probe
