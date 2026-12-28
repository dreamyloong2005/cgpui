#pragma once

#include <cstddef>
#include <functional>

namespace cgpui::detail {

// Counts only sampled publications, never inline callbacks or pending images.
struct MetalExternalObserver {
  using Report = std::function<void(bool)>;
  inline static thread_local MetalExternalObserver* current = nullptr;
  virtual Report record(std::size_t images, bool captured) = 0;

 protected:
  ~MetalExternalObserver() = default;
};

} // namespace cgpui::detail
