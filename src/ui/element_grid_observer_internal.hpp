#pragma once

#include "cgpui/core/geometry.hpp"

namespace cgpui {
class Element;
struct LayoutInput;
namespace detail { struct PlacementObserver; }
namespace grid_detail {
struct Axis;

struct AxisView { // Borrowed; normal Grid layout retains no snapshot.
  const Axis& axis;
  bool horizontal, reversed;
  int before, count;
};

struct LayoutObserver {
  detail::PlacementObserver* placements = nullptr;
  virtual void record(const Element&, Rect content, AxisView columns, AxisView rows) = 0;
 protected:
  ~LayoutObserver() = default;
};

class PlacementScope {
  const Element& owner_;
  detail::PlacementObserver* sink_;
 public:
  PlacementScope(const Element&, const LayoutInput&);
  ~PlacementScope();
  PlacementScope(const PlacementScope&) = delete;
  PlacementScope& operator=(const PlacementScope&) = delete;
};
} // namespace grid_detail
} // namespace cgpui
