#include "cgpui/ui/grid_overflow.hpp"

namespace cgpui {

// CSS Overflow §3: scrollable computed values come in pairs. Clip
// alone clips descendants without suppressing the automatic minimum.
bool GridOverflowAxes::scrollable() const {
  const auto scroll = [](GridOverflow a) {
    return a != GridOverflow::visible && a != GridOverflow::clip;
  };
  return scroll(x) || scroll(y);
}

GridOverflowAxes GridOverflowAxes::computed() const {
  if (!scrollable()) return *this;
  const auto adjust = [](GridOverflow a) {
    if (a == GridOverflow::visible) return GridOverflow::automatic;
    return a == GridOverflow::clip ? GridOverflow::hidden : a;
  };
  return {adjust(x), adjust(y)};
}

bool GridOverflowAxes::clips() const {
  return x != GridOverflow::visible || y != GridOverflow::visible;
}

} // namespace cgpui
