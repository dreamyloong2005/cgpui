#pragma once

#include <cstddef>
#include <functional>

namespace cgpui::detail {

// Borrow the observer only on the recording thread. Its report must remain
// valid independently of both the probe and the renderer facade.
struct NativeCompletionObserver {
  using Report = std::function<void(bool)>;
  inline static thread_local NativeCompletionObserver* current = nullptr;
  virtual Report record(std::size_t callbacks, bool captured) = 0;

 protected:
  ~NativeCompletionObserver() = default;
};

} // namespace cgpui::detail
