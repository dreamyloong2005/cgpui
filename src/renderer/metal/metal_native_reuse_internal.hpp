#pragma once

#include "../native_submission_internal.hpp"
#include "../external_submission_internal.hpp"
#include "../planning/offscreen_slots_internal.hpp"

#include <vector>

namespace cgpui::detail {

template<class Target>
auto metal_native_pins(const std::vector<Target>& targets) {
  struct Pin { NativePass::Handle pass; std::shared_ptr<void> lease; };
  using Pins = std::array<Pin, max_frame_native_passes>;
  auto pins = std::make_shared<Pins>();
  for (std::size_t i = 0; i < targets.size(); ++i) {
    const auto& slot = targets[i];
    (*pins)[i].pass = slot.pass;
    if (slot.external) (*pins)[i].lease = slot.external->lease;
  }
  return pins;
}

// The slot owns a pass until it is recycled. In-flight command buffers hold
// independent pins, so replacing a pass here cannot retire its payload early.
template<class Target>
void metal_assign_native_targets(std::vector<Target>& committed,
                                 std::span<const NativePass::Handle> requests,
                                 std::vector<Target>& next) {
  struct View {
    std::weak_ptr<const NativePass> snapshot;
    std::uint32_t width, height;
    bool imported;
  };
  next.swap(committed);
  committed.clear();
  if (next.size() < requests.size()) next.resize(requests.size());
  order_offscreen_slots<max_frame_native_passes>(next, requests, [](const Target& slot) {
    if (!slot.pass) return View{};
    return View{slot.pass, slot.pass->width, slot.pass->height, ExternalSubmission::external(*slot.pass)};
  }, [](const View& slot, const NativePass& request) {
    return slot.width == request.width && slot.height == request.height &&
           slot.imported == ExternalSubmission::external(request);
  });
  next.resize(requests.size());
  for (std::size_t i = 0; i < requests.size(); ++i) {
    auto& slot = next[i];
    const auto& pass = requests[i];
    if (!slot.pass || slot.pass->width != pass->width || slot.pass->height != pass->height)
      slot = Target{};
    slot.pass = pass;
  }
}

} // namespace cgpui::detail
