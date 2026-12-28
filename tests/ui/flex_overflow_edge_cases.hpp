#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <stdexcept>

namespace flex_overflow_edges {
using namespace cgpui;

inline std::unique_ptr<StyledElement> stripe() {
  auto child = std::make_unique<StyledElement>(Style{}.with_preferred_size({80, 40})
      .with_background_color(rgb(0, 128, 0)));
  child->assign_id({7});
  child->set_flex_item({.shrink=0});
  return child;
}

inline bool same(std::optional<Rect> clip, Rect r) {
  return clip && clip->origin.x == r.origin.x && clip->origin.y == r.origin.y &&
         clip->size.width == r.size.width && clip->size.height == r.size.height;
}

inline void verify(const Element& host, Rect wanted) {
  PaintList list;
  host.paint(list);
  const auto commands = list.commands();
  if (commands.size() != 5) throw std::runtime_error("expected four border sides and a stripe");
  const Rect sides[] = {{{10, 7}, {30, 1}}, {{37, 8}, {3, 40}},
                        {{10, 48}, {30, 3}}, {{10, 8}, {1, 40}}};
  for (unsigned i = 0; i < 4; ++i) {
    const auto& side = commands[i];
    if (side.kind != PaintCommandKind::solid_rect || side.clip_rect ||
        !same(side.solid_rect.rect, sides[i]))
      throw std::runtime_error("Flex overflow clipped or displaced the host border");
  }
  if (commands.back().kind != PaintCommandKind::solid_rect || !same(commands.back().clip_rect, wanted))
    throw std::runtime_error("Flex overflow cut must use the padding edge, excluding every border");
  const auto [origin, size] = wanted;
  const Point inside{origin.x + size.width - .25f, origin.y + 1};
  const Point outside{inside.x + .5f, inside.y};
  if (host.hit_test(inside).value != 7 || host.hit_test(outside).value == 7)
    throw std::runtime_error("Flex descendant ink and pointer clipping disagree");
}

inline void run() {
  const auto edge = Style{}.with_overflow(Overflow::hidden).with_border_color(rgb(128, 0, 128))
      .with_border_width({1, 3, 3, 1}).with_preferred_size({26, 40});
  FlexElement root(FlexStyle{});
  auto box = std::make_unique<StyledElement>(edge, stripe());
  auto& item = *box;
  root.append_child(std::move(box));
  (void)root.layout({});
  root.offset_layout({10, 7});
  verify(root, {{11, 8}, {26, 40}});
  verify(item, {{11, 8}, {26, 40}});
  // Reusing the widget outside CSS restores the legacy border-box clip.
  (void)item.layout({});
  PaintList plain;
  item.paint(plain);
  if (plain.commands().empty() || !same(plain.commands().back().clip_rect, item.layout_bounds().value()))
    throw std::runtime_error("retained Flex clip after a plain widget layout");
  FlexElement direct(FlexStyle{});
  direct.set_box_style(edge);
  direct.append_child(stripe());
  (void)direct.layout({});
  direct.offset_layout({10, 7});
  verify(direct, {{11, 8}, {26, 40}});
  const Rect custom{{15, 11}, {10, 20}};
  direct.set_box_style(edge.with_clip_rect(custom));
  verify(direct, custom);
  direct.set_box_style(edge);
  direct.set_flex_item({.scrollbar_gutters={6, 9}});
  (void)direct.layout({});
  direct.offset_layout({10, 7});
  verify(direct, {{11, 8}, {20, 31}});
  item.set_flex_item({.scrollbar_gutters={6, 9}});
  (void)root.layout({});
  root.offset_layout({10, 7});
  verify(item, {{11, 8}, {20, 31}});
}

} // namespace flex_overflow_edges
