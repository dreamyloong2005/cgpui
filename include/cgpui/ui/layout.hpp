#pragma once

#include "cgpui/core/pixel_scale.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace cgpui {

class ElementAnimationStateStore;
namespace grid_detail { struct ParentTracks; struct LayoutObserver; }
namespace flex_detail { struct ContainingBlock; struct LayoutObserver; }

struct LayoutConstraints {
  Size min_size;
  Size max_size{
      .width = std::numeric_limits<float>::infinity(),
      .height = std::numeric_limits<float>::infinity(),
  };
};

struct LayoutInput {
  LayoutConstraints constraints;
  DpiScale scale;
  ElementAnimationStateStore* animation_state_store = nullptr;
  std::uint64_t animation_scope_id = 0;
  std::uint64_t animation_time_ms = 0;
  // Borrowed only for the synchronous layout of a subgrid item.
  const grid_detail::ParentTracks* parent_tracks = nullptr;
  // A tight used size need not be a definite percentage basis (Flexbox §9.8).
  // Applies to the receiving box only, not its descendants.
  bool indefinite_width = false, indefinite_height = false;
  // Borrowed only for synchronous layout. Static flex containers translate
  // the positioned ancestor's padding box and retain its logical axes.
  const flex_detail::ContainingBlock* positioned_block = nullptr;
  // Borrowed for this synchronous layout only; propagate with child inputs.
  grid_detail::LayoutObserver* grid_observer = nullptr;
  flex_detail::LayoutObserver* flex_observer = nullptr;
};

struct LayoutOutput {
  Point origin;
  Size size;
};

[[nodiscard]] inline Size constrain_size(
    Size preferred,
    LayoutConstraints constraints) {
  return Size{
      .width =
          std::clamp(preferred.width,
                     constraints.min_size.width,
                     constraints.max_size.width),
      .height =
          std::clamp(preferred.height,
                     constraints.min_size.height,
                     constraints.max_size.height),
  };
}

} // namespace cgpui
