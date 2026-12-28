// Explicit native control: one adapter and one queue policy per fresh process.
#include <cstdio>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

namespace {
using Microsoft::WRL::ComPtr;
constexpr unsigned rounds = 300;

bool checked(HRESULT result, const char* operation) {
  if (SUCCEEDED(result)) return true;
  std::fprintf(stderr, "%s failed: HRESULT=0x%08lx\n", operation, static_cast<unsigned long>(result));
  return false;
}

bool open_device(DXGI_GPU_PREFERENCE preference, ComPtr<ID3D12Device>& device) {
  ComPtr<IDXGIFactory6> factory;
  if (!checked(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)), "CreateDXGIFactory2")) return false;
  for (UINT index = 0;; ++index) {
    ComPtr<IDXGIAdapter1> adapter;
    const auto found = factory->EnumAdapterByGpuPreference(index, preference, IID_PPV_ARGS(&adapter));
    if (!checked(found, "EnumAdapterByGpuPreference")) return false;
    DXGI_ADAPTER_DESC1 info{};
    if (!checked(adapter->GetDesc1(&info), "GetDesc1")) return false;
    if (info.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
    const auto result = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device));
    if (result == DXGI_ERROR_UNSUPPORTED || result == E_NOINTERFACE || result == E_NOTIMPL) continue;
    if (!checked(result, "D3D12CreateDevice")) return false;
    char name[512]{};
    if (!WideCharToMultiByte(CP_UTF8, 0, info.Description, -1, name, sizeof(name), nullptr, nullptr)) {
      std::fprintf(stderr, "adapter name conversion failed: %lu\n", GetLastError());
      return false;
    }
    const auto luid = (UINT64(UINT(info.AdapterLuid.HighPart)) << 32) | info.AdapterLuid.LowPart;
    std::printf("luid=%llu name=\"%s\"\n", luid, name);
    return true;
  }
}

bool sample(const char* phase, unsigned round) {
  DWORD handles = 0;
  if (!GetProcessHandleCount(GetCurrentProcess(), &handles)) {
    std::fprintf(stderr, "GetProcessHandleCount failed: %lu\n", GetLastError());
    return false;
  }
  std::printf("phase=%s round=%u handles=%lu\n", phase, round, handles);
  std::fflush(stdout);
  return true;
}

bool signal_and_confirm(ID3D12CommandQueue& queue, ID3D12Fence& fence, UINT64 value) {
  if (!checked(queue.Signal(&fence, value), "Signal")) return false;
  // Avoid allocating any wait handles. A removed device returns UINT64_MAX, not completion.
  const auto deadline = GetTickCount64() + 10000;
  while (fence.GetCompletedValue() < value && GetTickCount64() < deadline) Sleep(1);
  const auto completed = fence.GetCompletedValue();
  if (completed == value) return true;
  std::fprintf(stderr, "unconfirmed signal=%llu completed=%llu\n", value, completed);
  return false;
}

bool exercise(ID3D12Device& device, std::string_view mode) {
  const D3D12_COMMAND_QUEUE_DESC desc{.Type = D3D12_COMMAND_LIST_TYPE_DIRECT};
  ComPtr<ID3D12Fence> fence;
  if (mode == "signal" &&
      !checked(device.CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), "CreateFence")) return false;
  ComPtr<ID3D12CommandQueue> persistent;
  if (mode == "reuse" &&
      !checked(device.CreateCommandQueue(&desc, IID_PPV_ARGS(&persistent)), "CreateCommandQueue")) return false;
  if (!sample("baseline", 0)) return false;
  for (unsigned round = 1; round <= rounds; ++round) {
    ComPtr<ID3D12CommandQueue> queue = persistent;
    if (!queue && !checked(device.CreateCommandQueue(&desc, IID_PPV_ARGS(&queue)), "CreateCommandQueue"))
      return false;
    if (fence && !signal_and_confirm(*queue.Get(), *fence.Get(), round)) return false;
    queue.Reset();
    if (round % 25 == 0 && !sample("loop", round)) return false;
  }
  return checked(device.GetDeviceRemovedReason(), "GetDeviceRemovedReason");
}
} // namespace

int main(int argc, char** argv) {
  const std::string_view selector = argc > 1 ? argv[1] : "";
  const std::string_view mode = argc > 2 ? argv[2] : "";
  if (argc != 3 || (selector != "high_performance" && selector != "minimum_power") ||
      (mode != "churn" && mode != "reuse" && mode != "signal")) {
    std::fputs("usage: dx12_queue_lifetime_probe high_performance|minimum_power churn|reuse|signal\n", stderr);
    return 2;
  }
  std::printf("selector=%s mode=%s\n", argv[1], argv[2]);
  const auto preference = selector == "high_performance" ? DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE
                                                         : DXGI_GPU_PREFERENCE_MINIMUM_POWER;
  ComPtr<ID3D12Device> device;
  if (!open_device(preference, device) || !exercise(*device.Get(), mode)) return 1;
  if (!sample("queues_released", rounds)) return 1;
  device.Reset();
  if (!sample("device_released", rounds)) return 1;
  Sleep(2000);
  return sample("after_2s", rounds) ? 0 : 1;
}
#else
int main() {
  std::fputs("DX12 queue lifetime probe requires Windows\n", stderr);
  return 2;
}
#endif
