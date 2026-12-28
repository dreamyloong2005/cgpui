#include "image_audit.hpp"

#include <windows.h>
#include <d3d12.h>
#include <new>
#include <utility>

namespace lab::scene3d::probe {
namespace {
// A private-data interface belongs to the resource, not to the slot that
// happened to create it. Do not call SetPrivateData again on this GUID.
constexpr GUID tag{0xec46ecbe, 0x63f9, 0x4244, {0x93, 0x0a, 0x21, 0x73, 0x90, 0x83, 0xcc, 0x17}};

class Marker final : public IUnknown {
 public:
  explicit Marker(std::shared_ptr<RetireCount> counter) : counter_(std::move(counter)) {}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (iid != __uuidof(IUnknown)) return E_NOINTERFACE;
    *out = static_cast<IUnknown*>(this);
    AddRef();
    return S_OK;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
  ULONG STDMETHODCALLTYPE Release() override {
    const auto remaining = --refs_;
    if (!remaining) {
      ++*counter_;
      delete this;
    }
    return remaining;
  }

 private:
  std::atomic<ULONG> refs_{1};
  std::shared_ptr<RetireCount> counter_;
};
} // namespace

bool mark_texture(void* borrowed, std::shared_ptr<RetireCount> retired) noexcept {
  auto* marker = new (std::nothrow) Marker(std::move(retired));
  if (!marker) return false;
  const auto result = static_cast<ID3D12Resource*>(borrowed)->SetPrivateDataInterface(tag, marker);
  marker->Release();
  return SUCCEEDED(result);
}

} // namespace lab::scene3d::probe
