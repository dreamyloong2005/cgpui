#pragma once

#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <stdexcept>

namespace flex_image_paint_cases {
using namespace cgpui;

inline void check(const ImageElement& image, float x, float y) {
  PaintList list;
  image.paint(list);
  const auto bounds = image.layout_bounds().value();
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::image) continue;
    const auto& r = cmd.image.bounds;
    if (r.origin.x != bounds.origin.x + x || r.origin.y != bounds.origin.y + y ||
        r.size.width != 24 || r.size.height != 16)
      throw std::runtime_error("Flex image content must start inside the used border and padding, not margin");
    return;
  }
  throw std::runtime_error("missing native image paint");
}

inline void run() {
  for (bool vertical : {false, true}) {
    FlexStyle flex{.align_items=FlexAlign::flex_start};
    if (vertical) flex.writing_mode = FlexWritingMode::vertical_rl;
    FlexElement parent(flex);
    Style style;
    style.margin.left = 7;
    style.margin.top = 9;
    style.padding.left = 3;
    style.padding.bottom = 4;
    style.border_width = edges(2);
    ImageAssetDescriptor asset{.id={1}, .logical_size={24, 16}};
    auto item = std::make_unique<ImageElement>(ImageElementKind::image, image_source(asset),
                                                StyleState{.base=style});
    GridPlacement p;
    p.padding.top = GridEdgeLength{.percent=10};
    p.padding.right = GridEdgeLength{.percent=5};
    item->set_grid_placement(p);
    const auto* image = item.get();
    parent.append_child(std::move(item));
    for (float length : {100.f, 200.f}) {
      parent.set_box_style(Style{}.with_preferred_size(vertical ? Size{80, length} : Size{length, 80}));
      (void)parent.layout({});
      const auto r = image->layout_bounds().value();
      if (r.size.width != 31 + length / 20 || r.size.height != 24 + length / 10)
        throw std::runtime_error("image allocation must include resolved decorations exactly once");
      check(*image, 5, 2 + length / 10);
    }
    // A new widget layout must not retain the previous CSS allocation.
    (void)image->layout({});
    check(*image, 10, 9);
  }
}
} // namespace flex_image_paint_cases
