#include "device_access_internal.hpp"

#include <atomic>
#include <chrono>
#include <stop_token>

namespace cgpui::media {
namespace {

// No reference to the watcher, enumerator or application. An auto-reset
// event coalesces bursts and retains a notification before the first wait.
class Notifications final : public IMMNotificationClient {
 public:
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) noexcept override {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (iid != __uuidof(IMMNotificationClient) && iid != __uuidof(IUnknown)) return E_NOINTERFACE;
    *out = static_cast<IMMNotificationClient*>(this);
    AddRef();
    return S_OK;
  }

  ULONG STDMETHODCALLTYPE AddRef() noexcept override {
    return references_.fetch_add(1, std::memory_order_relaxed) + 1;
  }

  ULONG STDMETHODCALLTYPE Release() noexcept override {
    const auto left = references_.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (!left) delete this;
    return left;
  }

  HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) noexcept override { return notify(); }
  HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) noexcept override { return notify(); }
  HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) noexcept override { return notify(); }
  HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, PROPERTYKEY) noexcept override { return notify(); }
  HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole, LPCWSTR) noexcept override {
    return flow == eCapture ? S_OK : notify();
  }

  const HANDLE changed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  std::atomic<bool> failed{false};

 private:
  ~Notifications() {
    if (changed) CloseHandle(changed);
  }

  HRESULT notify() noexcept {
    // Keep just the event sink alive if the owner is unregistering.
    AddRef();
    const bool ok = SetEvent(changed) != FALSE;
    if (!ok) failed.store(true);
    Release();
    return ok ? S_OK : E_FAIL;
  }

  std::atomic<ULONG> references_{1};
};

class EndpointWatch final : public OutputWatch {
 public:
  bool subscribe() {
    if (!access_.devices || !interrupt_) return false;
    sink_.Attach(new Notifications);
    if (!sink_.Get()->changed) return false;
    registered_ = SUCCEEDED(access_.devices->RegisterEndpointNotificationCallback(sink_.Get()));
    return registered_;
  }

  ~EndpointWatch() override {
    if (registered_) access_.devices->UnregisterEndpointNotificationCallback(sink_.Get());
    if (interrupt_) CloseHandle(interrupt_);
  }

  Result<bool> wait(std::chrono::milliseconds timeout, std::stop_token stop) override {
    if (timeout.count() < 0 || timeout.count() > 60'000) return std::unexpected(Error::unsupported);
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    const auto* sink = sink_.Get();
    if (sink->failed.load() || !ResetEvent(interrupt_)) return std::unexpected(Error::unavailable);

    // Give cancellation precedence without converting it into a change
    // on the next call. Never reset the endpoint event before waiting.
    const HANDLE signals[]{interrupt_, sink->changed};
    std::stop_callback cancel(stop, [event = interrupt_]() noexcept { SetEvent(event); });
    const auto result = WaitForMultipleObjects(2, signals, FALSE, static_cast<DWORD>(timeout.count()));
    if (stop.stop_requested()) {
      if (result == WAIT_OBJECT_0 + 1) SetEvent(sink->changed);
      return std::unexpected(Error::cancelled);
    }
    if (sink->failed.load()) return std::unexpected(Error::unavailable);
    if (result == WAIT_TIMEOUT) return false;
    if (result == WAIT_OBJECT_0 + 1) return true;
    return std::unexpected(Error::unavailable);
  }

 private:
  // MMDevice registration borrows the callback. Hold our reference through
  // unregister and enumerator teardown, independently of any COM references.
  Microsoft::WRL::ComPtr<Notifications> sink_;
  xaudio::DeviceAccess access_;
  HANDLE interrupt_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  bool registered_ = false;
};
} // namespace

Result<std::unique_ptr<OutputWatch>> watch_xaudio_devices() try {
  auto watch = std::make_unique<EndpointWatch>();
  if (!watch->subscribe()) return std::unexpected(Error::unavailable);
  return watch;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
