#pragma once

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

namespace grid_wpt {

// The WPT script forces a layout before assigning src, or runs at load.
// Keep both the image and every ancestor alive through both layouts. A
// pending source has no natural dimensions and is never sent to paint.
inline void flush_pending_image(cgpui::GridElement& root, const cgpui::LayoutInput& input) {
  using namespace cgpui;
  ImageElement* target = nullptr;
  const auto visit = [&](auto&& self, Element& item) -> void {
    if (auto* parent = dynamic_cast<GridElement*>(&item)) {
      for (const auto& child : parent->children()) self(self, *child);
    } else if (auto* image = dynamic_cast<ImageElement*>(&item)) {
      if (target || !image->asset().id.value || !image->asset().pixel_width || !image->asset().pixel_height)
        throw std::runtime_error("expected one loaded Grid image");
      target = image;
    }
  };
  visit(visit, root);
  if (!target) throw std::runtime_error("missing Grid image target");
  auto loaded = target->source();
  target->set_source({});
  (void)root.layout_grid(input);
  if (!target->layout_bounds()) throw std::runtime_error("missing initial image layout");
  target->set_source(std::move(loaded));
}

} // namespace grid_wpt
