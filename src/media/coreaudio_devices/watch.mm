#include "cgpui/media/coreaudio_devices.hpp"

#include <CoreAudio/CoreAudio.h>
#include <dispatch/dispatch.h>

#include <condition_variable>
#include <mutex>
#include <utility>

namespace cgpui::media {
namespace {
using namespace std::chrono_literals;

constexpr AudioObjectPropertyAddress observed[] = {
    {kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain},
    {kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain},
};

// The callback only invalidates a snapshot. Never query the HAL or invoke
// the application on the dispatch queue. Preserve changes before first wait.
struct Signal {
  std::mutex mutex;
  std::condition_variable_any wake;
  bool pending = false;

  void changed() {
    {
      std::lock_guard lock(mutex);
      pending = true;
    }
    wake.notify_one();
  }
};

class Watch final : public OutputWatch {
 public:
  bool subscribe() {
    if (!queue_) return false;
    // ARC stores one heap block, so both remove calls use the exact block
    // and queue used for registration. Never capture the owning Watch.
    const std::weak_ptr<Signal> weak = signal_;
    listener_ = ^(UInt32, const AudioObjectPropertyAddress*) {
      if (const auto signal = weak.lock()) signal->changed();
    };
    for (const auto& property : observed) {
      if (AudioObjectAddPropertyListenerBlock(kAudioObjectSystemObject, &property, queue_, listener_) != noErr)
        return false;
      ++registered_;
    }
    return true;
  }

  ~Watch() override {
    // Even a partially registered subscription can have callbacks in flight.
    // Queued blocks see an expired weak pointer, or keep only Signal alive.
    signal_.reset();
    while (registered_) {
      const auto& property = observed[--registered_];
      AudioObjectRemovePropertyListenerBlock(kAudioObjectSystemObject, &property, queue_, listener_);
    }
  }

  Result<bool> wait(std::chrono::milliseconds timeout, std::stop_token stop) override {
    if (timeout < 0ms || timeout > 60s) return std::unexpected(Error::unsupported);
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    auto& signal = *signal_;
    std::unique_lock lock(signal.mutex);
    if (timeout > 0ms)
      signal.wake.wait_for(lock, stop, timeout, [&] { return signal.pending; });
    // Cancellation must not consume a concurrent device notification.
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    return std::exchange(signal.pending, false);
  }

 private:
  std::shared_ptr<Signal> signal_ = std::make_shared<Signal>();
  dispatch_queue_t queue_ = dispatch_get_global_queue(QOS_CLASS_UTILITY, 0);
  AudioObjectPropertyListenerBlock listener_{};
  std::size_t registered_ = 0;
};
} // namespace

Result<std::unique_ptr<OutputWatch>> watch_coreaudio_devices() try {
  auto watch = std::make_unique<Watch>();
  if (!watch->subscribe()) return std::unexpected(Error::unavailable);
  return watch;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
