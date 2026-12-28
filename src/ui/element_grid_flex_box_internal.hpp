#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"

namespace cgpui::grid_detail {

// Grid aligns margin boxes. Native CSS Flex sizes and paints a border box.
struct FlexBox {
  static void resolve(const Element& item, float basis, bool css);
  static Style* used(const Element* node);
  static EdgeSizes begin(const FlexElement& box, LayoutInput& input);
  static LayoutOutput finish(const FlexElement& box, LayoutOutput result, EdgeSizes margin);
  static std::optional<Rect> border(const FlexElement& box);
};

} // namespace cgpui::grid_detail
