#pragma once

#include "cgpui/ui/element_ids.hpp"

namespace cgpui {
class ElementTree;
class StyledElement;

namespace flex_detail {

// Only suppress broadcasts during the event whose owned route is already
// being dispatched. Detached blocks and nested dispatches remain independent.
class OwnedRouteDispatch {
 public:
  OwnedRouteDispatch(const ElementTree* tree, ElementId target);
  ~OwnedRouteDispatch();
  OwnedRouteDispatch(const OwnedRouteDispatch&) = delete;
  OwnedRouteDispatch& operator=(const OwnedRouteDispatch&) = delete;

  static bool routed(const StyledElement& block, ElementId target);

 private:
  ElementId previous_;
};

} // namespace flex_detail
} // namespace cgpui
