#pragma once

#include "cgpui/core/geometry.hpp"

#include <cstddef>

namespace cgpui {
class Element;
namespace detail { struct PlacementObserver; }
namespace flex_detail {

// Borrowed during layout. Bounds are physical and local to the owner;
// margins follow flex-start to flex-end. Nested owners may interleave.
struct LayoutObserver {
  detail::PlacementObserver* placements = nullptr;
  virtual bool begin(const Element& owner, Rect content, bool horizontal, bool main_reversed,
                     bool cross_reversed, float gap, float line_gap, std::size_t lines, std::size_t items) = 0;
  virtual void line(const Element& owner, Rect bounds, float free_space, float auto_margin, float spacing) = 0;
  virtual void item(const Element& owner, Rect bounds, int order, float margin_before, float margin_after,
                    bool auto_before, bool auto_after) = 0;
 protected:
  ~LayoutObserver() = default;
};
} // namespace flex_detail
} // namespace cgpui
