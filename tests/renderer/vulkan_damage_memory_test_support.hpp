#pragma once

#include "cgpui/renderer/renderer_backend_info.hpp"

#include <cstdint>
#include <memory>
#include <optional>

namespace cgpui_test {

// Process usage at the sample point, not peak usage or total adapter load.
struct DamageMemory {
  std::uint64_t local_bytes;
  std::uint64_t nonlocal_bytes;
  std::uint64_t private_bytes;
};

class DamageMemorySampler {
 public:
  DamageMemorySampler() noexcept;
  ~DamageMemorySampler();
  DamageMemorySampler(const DamageMemorySampler&) = delete;
  DamageMemorySampler& operator=(const DamageMemorySampler&) = delete;

  // The probe admits node 0 only; never substitute the default adapter.
  [[nodiscard]] bool initialize(const cgpui::RendererBackendInfo& info) noexcept;
  [[nodiscard]] std::optional<DamageMemory> sample() const noexcept;

 private:
  struct Binding;
  std::unique_ptr<Binding> binding_;
};

} // namespace cgpui_test
