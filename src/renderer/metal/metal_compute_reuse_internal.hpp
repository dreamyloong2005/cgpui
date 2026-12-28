#pragma once

#include "../compute_submission_internal.hpp"
#include "../planning/offscreen_slots_internal.hpp"

namespace cgpui::detail {

// Unlike the image-only passes, a match must cover both storage buffers.
// Keep programs out of the key: every dispatch clears sums and redraws.
template<class Target>
void metal_assign_compute_targets(std::vector<Target>& committed,
                                  std::span<const ComputePass::Handle> requests,
                                  std::vector<Target>& next) {
  const auto fits = [](const Target& slot, const ComputePass& job) {
    return slot.width == job.width && slot.height == job.height &&
           slot.input_count == job.input.size() && slot.output_count == job.output_count;
  };
  next.swap(committed);
  committed.clear();
  if (next.size() < requests.size()) next.resize(requests.size());
  order_offscreen_slots<max_frame_computes>(next, requests,
      [](const Target& slot) -> const Target& { return slot; }, fits);
  next.resize(requests.size());
  for (std::size_t i = 0; i < next.size(); ++i) {
    auto& target = next[i];
    if (!fits(target, *requests[i])) target = Target{};
    if (target.snapshot.lock() != requests[i]) target.uploaded.reset();
    target.snapshot = requests[i];
  }
}

} // namespace cgpui::detail
