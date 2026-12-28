#include "vulkan_damage_memory_test_support.hpp"

#ifndef PSAPI_VERSION
#define PSAPI_VERSION 2
#endif
#include <windows.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <wrl/client.h>

#include <bit>
#include <new>
#include <type_traits>
#include <utility>

namespace cgpui_test {
using Microsoft::WRL::ComPtr;

struct DamageMemorySampler::Binding {
  // Keep DXGI loaded until after the adapter's final Release().
  std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)> module{
      LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), FreeLibrary};
  ComPtr<IDXGIAdapter3> adapter;
};

DamageMemorySampler::DamageMemorySampler() noexcept = default;
DamageMemorySampler::~DamageMemorySampler() = default;

bool DamageMemorySampler::initialize(const cgpui::RendererBackendInfo& info) noexcept {
  binding_.reset();
  if (info.backend != cgpui::RendererBackend::vulkan || !info.adapter_luid) return false;
  std::unique_ptr<Binding> candidate(new (std::nothrow) Binding);
  if (!candidate || !candidate->module) return false;
  const auto create = std::bit_cast<decltype(&CreateDXGIFactory1)>(
      GetProcAddress(candidate->module.get(), "CreateDXGIFactory1"));
  ComPtr<IDXGIFactory4> factory;
  if (!create || FAILED(create(IID_PPV_ARGS(&factory))) || !factory) return false;
  const auto luid = std::bit_cast<LUID>(*info.adapter_luid);
  if (FAILED(factory->EnumAdapterByLuid(luid, IID_PPV_ARGS(&candidate->adapter))) ||
      !candidate->adapter) return false;
  binding_ = std::move(candidate);
  return true;
}

std::optional<DamageMemory> DamageMemorySampler::sample() const noexcept {
  if (!binding_) return std::nullopt;
  DXGI_QUERY_VIDEO_MEMORY_INFO local{}, nonlocal{};
  PROCESS_MEMORY_COUNTERS_EX process{};
  const auto& adapter = binding_->adapter;
  // An unavailable segment is not a sample of zero bytes (even on UMA).
  if (FAILED(adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &local)) ||
      FAILED(adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &nonlocal)) ||
      !K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&process),
                               sizeof(process))) return std::nullopt;
  return DamageMemory{local.CurrentUsage, nonlocal.CurrentUsage, process.PrivateUsage};
}

} // namespace cgpui_test
