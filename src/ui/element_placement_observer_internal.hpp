#pragma once

#include "cgpui/ui/layout.hpp"

namespace cgpui {
class Element;

namespace detail {
// A CSS container may be laid out repeatedly before any nodes are bound.
// Both optional sinks share the same synchronous placement boundaries.
struct PlacementObserver {
  virtual void enter(const Element& owner) = 0;
  virtual void leave(const Element& owner) noexcept = 0;
  virtual void grid(const Element& owner) = 0;
 protected:
  ~PlacementObserver() = default;
};
} // namespace detail

namespace flex_detail {
class PlacementScope {
 public:
  PlacementScope(const Element&, LayoutInput&);
  ~PlacementScope();
  PlacementScope(const PlacementScope&) = delete;
  PlacementScope& operator=(const PlacementScope&) = delete;
  void restore(LayoutInput&) const;
 private:
  const Element& owner_;
  LayoutObserver* flex_;
  grid_detail::LayoutObserver* grid_;
  detail::PlacementObserver* sink_;
};
} // namespace flex_detail
} // namespace cgpui
