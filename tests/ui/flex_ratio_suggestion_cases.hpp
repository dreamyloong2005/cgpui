#pragma once

#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <stdexcept>

namespace ratio_suggestions {
using namespace cgpui;

inline void image(FlexFlow direction, Style style, Size expected, GridPlacement p = {},
                  bool border_box = true, bool vertical = false) {
  FlexStyle flex{.direction=direction, .align_items=FlexAlign::flex_start};
  if (vertical) flex.writing_mode = FlexWritingMode::vertical_rl;
  FlexElement root(flex);
  root.set_box_style(Style{}.with_preferred_size({50, 50}));
  style.padding.left = 10;
  style.padding.top = 30;
  if (!p.aspect_ratio) p.aspect_ratio = GridAspectRatio{2, 1};
  ImageAssetDescriptor asset{.id={1}, .logical_size={100, 100}};
  auto item = std::make_unique<ImageElement>(ImageElementKind::image, image_source(asset),
                                             StyleState{.base=style});
  item->set_flex_item({.border_box=border_box});
  item->set_grid_placement(p);
  root.append_child(std::move(item));
  (void)root.layout({});
  const auto box = root.children().front()->layout_bounds()->size;
  if (box.width != expected.width || box.height != expected.height)
    throw std::runtime_error("preferred ratio transfer must use its sizing box and automatic main minimum");
}

inline void block(GridPlacement p, Size expected) {
  p.aspect_ratio = GridAspectRatio{2, 1};
  auto it = div().flex_item({.border_box=true}).child(div().size(100, 100)).build();
  auto& child = dynamic_cast<StyledElement&>(*it);
  Style style;
  style.padding.left = 10;
  style.padding.top = 30;
  child.set_box_style(style);
  child.set_grid_placement(p);
  FlexElement root(FlexStyle{.align_items=FlexAlign::flex_start});
  root.set_box_style(Style{}.with_preferred_size({50, 50}));
  root.append_child(std::move(it));
  (void)root.layout({});
  const auto box = child.layout_bounds()->size;
  if (box.width != expected.width || box.height != expected.height)
    throw std::runtime_error("non-replaced automatic size must honor content and cross constraints");
}

inline void run() {
  constexpr auto row = FlexFlow::row, col = FlexFlow::column;
  const Style fixed{.preferred_size={0, 80}};
  image(row, fixed, {160, 80});
  image(row, fixed, {60, 80}, {.aspect_ratio=GridAspectRatio{2, 1, true}});
  image(row, fixed, {170, 110}, {}, false);
  image(row, fixed, {50, 80}, {.scrollable_x=true});
  image(row, {.preferred_size={90, 80}}, {90, 80});
  image(row, {.min_size={0, 60}}, {120, 60});
  image(row, {}, {110, 55});
  image(col, {}, {110, 55});
  image(col, {}, {110, 80}, {}, false);
  image(col, {}, {100, 50}, {.scrollable_y=true});
  image(col, {.preferred_size={80, 0}}, {80, 40});
  image(col, {}, {260, 130}, {}, true, true);
  block({}, {110, 130});
  block({.limits={.min_height=GridItemLimit{0}}}, {110, 55});
  block({.limits={.max_height=GridItemLimit{70}}}, {110, 70});
  block({.limits={.min_height=GridItemLimit{60}}}, {120, 60});
  block({.scrollable_x=true, .scrollable_y=true}, {50, 30});
}

} // namespace ratio_suggestions
