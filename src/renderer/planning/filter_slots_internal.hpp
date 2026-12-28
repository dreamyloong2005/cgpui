#pragma once

#include "../filter_submission_internal.hpp"

#include "offscreen_slots_internal.hpp"

namespace cgpui::detail {

struct FilterSlotView {
  std::uint32_t width, height;
  const std::weak_ptr<const ImageFilter>& snapshot;
};

template<class Targets, class Describe>
void order_filter_slots(Targets& slots, std::span<const ImageFilter::Handle> requests,
                        Describe describe) {
  order_offscreen_slots<max_frame_filters>(slots, requests, describe);
}

} // namespace cgpui::detail
