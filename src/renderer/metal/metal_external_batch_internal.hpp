#pragma once

#include "../native_submission_internal.hpp"
#include "cgpui/renderer/external_metal.hpp"

namespace cgpui::detail {

// Disengaged = inline target. Engaged with no texture = a transparent
// publication. Keep those cases distinct even when a slot gets recycled.
using MetalImport = std::optional<MetalExternalImage>;
struct MetalExternalBatch {
  std::array<MetalImport, max_frame_native_passes> imports{};

  [[nodiscard]] Result<void> collect(void* device, std::span<const NativePass::Handle> passes);
  // Poll only after validating the entire batch, including unfinished images.
  using Counter = std::uint64_t (*)(void* event) noexcept;
  [[nodiscard]] Result<void> poll(Counter counter);
};

} // namespace cgpui::detail
