#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/flex_fragment_paint.hpp"
#include "cgpui/ui/paint.hpp"

#include <stdexcept>

namespace flex_fragment_checks {
using namespace cgpui;

inline int sample(const PaintList& list, Point p) {
  int pixel = 0;
  for (const auto& command : list.commands()) {
    const auto t = command.metadata.transform;
    if (command.kind != PaintCommandKind::solid_rect || command.metadata.opacity != 1 ||
        t != AffineTransform::translation(t.translate_x, t.translate_y))
      throw std::runtime_error("non-solid page paint");
    if (command.clip_rect && !contains(*command.clip_rect, p)) continue;
    if (contains(command.solid_rect.rect, {p.x-t.translate_x, p.y-t.translate_y}))
      pixel = static_cast<int>(command.solid_rect.color.r*8);
  }
  return pixel;
}

inline std::unique_ptr<StyledElement> swatch(Size size, int color) {
  auto style = Style{}.with_preferred_size(size);
  style.background_color = Color{color/8.f, 0, 0};
  return std::make_unique<StyledElement>(style);
}

inline void vertical_ink() {
  using W = FlexWritingMode;
  for (auto mode : {W::vertical_rl, W::vertical_lr, W::sideways_rl, W::sideways_lr}) {
    for (bool reverse : {false, true}) {
      FlexElement root(FlexStyle{.direction=reverse ? FlexFlow::column_reverse : FlexFlow::column,
                                 .wrap=FlexWrap::wrap_reverse, .row_gap=6, .writing_mode=mode});
      root.set_box_style(Style{}.with_preferred_size({66, 100}));
      for (int i = 0; i < 4; ++i) {
        auto item = swatch({i%2 ? 20.f : 40.f, 50}, i+1);
        if (!i) item->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::force}});
        root.append_child(std::move(item));
      }
      (void)root.layout({});
      root.offset_layout({19, 23});
      for (int page = 0; page < 2; ++page) {
        PaintList list;
        paint_flex_fragment(root, list, {{3, 7}, {66, 100}}, 66, page).value();
        const bool right = mode == W::vertical_rl || mode == W::sideways_rl;
        const int first = reverse ? 20 : 40;
        for (int y = 0; y < 100; ++y) for (int x = 0; x < 66; ++x) {
          const int d = right ? 65-x : x;
          const bool forced = (y >= 50) != (mode == W::sideways_lr);
          int color = 0;
          if (forced && !page && d < first) color = reverse ? 2 : 1;
          if (forced && page && d < 60-first) color = reverse ? 1 : 2;
          if (!forced && !page && d < first) color = reverse ? 4 : 3;
          if (!forced && !page && d >= first+6) color = reverse ? 3 : 4;
          if (sample(list, {3.5f+x, 7.5f+y}) != color)
            throw std::runtime_error("vertical page continuation painted in wrong column or direction");
        }
      }
    }
  }
}
} // namespace flex_fragment_checks
