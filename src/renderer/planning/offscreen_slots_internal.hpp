#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <utility>

namespace cgpui::detail {

// Requests have already passed visibility, uniqueness and budget checks.
// The native owners provide at least requests.size() slots (at most four).
// Reserve live identities first, then recycle matching extents. Swapping
// whole slots keeps the attachments, descriptors and submission state together.
// No draw commands, asset IDs or request order are changed by this operation.
template<std::size_t Capacity, class Targets, class Handle, class Describe, class Fits>
void order_offscreen_slots(Targets& slots, std::span<const Handle> requests,
                           Describe describe, Fits fits) {
  std::array<bool, Capacity> reserved{};
  for (bool exact : {true, false}) {
    for (std::size_t i = 0; i < requests.size(); ++i) {
      if (reserved[i]) continue;
      const auto& request = requests[i];
      for (std::size_t j = 0; j < slots.size(); ++j) {
        if (reserved[j]) continue;
        const auto& candidate = describe(slots[j]);
        if (!fits(candidate, *request)) continue;
        if (exact && candidate.snapshot.lock() != request) continue;
        if (i != j) std::swap(slots[i], slots[j]);
        reserved[i] = true;
        break;
      }
    }
  }
}

template<std::size_t Capacity, class Targets, class Handle, class Describe>
void order_offscreen_slots(Targets& slots, std::span<const Handle> requests, Describe describe) {
  order_offscreen_slots<Capacity>(slots, requests, describe, [](const auto& slot, const auto& request) {
    return slot.width == request.width && slot.height == request.height;
  });
}

} // namespace cgpui::detail
