#pragma once

#include <cstddef>
#include <functional>

namespace cgpui::detail {

// Only the recording thread sees this borrowed observer. A reporter must
// outlive it independently: completion may run on another thread after teardown.
struct ComputeCompletionObserver {
  using Report = std::function<void(bool)>;
  inline static thread_local ComputeCompletionObserver* current = nullptr;
  virtual Report record(std::size_t dispatches, bool captured) = 0;

 protected:
  ~ComputeCompletionObserver() = default;
};

} // namespace cgpui::detail
