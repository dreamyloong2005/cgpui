#pragma once

#include "../planning/filter_slots_internal.hpp"

#include <vector>

namespace cgpui::detail {

// T is the owning Metal target or a move-only test double. Reserve exact
// matches before recycling by size: [A,B] -> [C,A] must not overwrite A.
// The caller supplies unique, visible requests within the four-slot budget.
template<class T>
void metal_assign_filter_targets(std::vector<T>& committed,
                                 std::span<const ImageFilter::Handle> requests,
                                 std::vector<T>& next) {
  next.swap(committed);
  committed.clear();
  if (next.size() < requests.size()) next.resize(requests.size());
  order_filter_slots(next, requests, [](const T& target) {
    return FilterSlotView{target.width, target.height, target.snapshot};
  });
  next.resize(requests.size());
  for (std::size_t i = 0; i < next.size(); ++i) {
    auto& target = next[i];
    const auto& filter = requests[i];
    if (target.width != filter->width || target.height != filter->height) target = T{};
    else if (target.snapshot.lock() != filter) target.uploaded.reset();
  }
}

} // namespace cgpui::detail
