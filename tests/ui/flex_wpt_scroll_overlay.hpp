#pragma once

#include "flex_wpt_visual_ink.hpp"
#include "cgpui/ui/flex_scroll.hpp"

namespace flex_wpt::scroll_detail {

// The Flex API exposes scroll ranges; the host owns the overlay theme.
// Use the same unscrolled, proportional thumb on both auto overflow axes.
inline void overlay(cgpui::PaintList& list, const cgpui::Element& host, std::ostream& out) {
  using namespace cgpui;
  const auto m = flex_scroll_metrics(host);
  if (!m || m->min_offset.x || m->min_offset.y) throw std::runtime_error("invalid history scrollport");
  const auto p = host.layout_bounds().value().origin;
  const auto [w, h] = m->client;
  out << w << ' ' << h << ' ' << m->scroll.width << ' ' << m->scroll.height << ' '
      << m->max_offset.x << ' ' << m->max_offset.y;
  constexpr float bar = 8;
  if (!(w > bar && h > bar)) throw std::runtime_error("invalid overlay size");
  const auto track = rgb(240, 240, 240), thumb = rgb(128, 128, 128);
  if (m->max_offset.y > 0) {
    const Point start{p.x + w - bar, p.y};
    list.fill_rect({start, {bar, h}}, track);
    list.fill_rect({start, {bar, h*h/m->scroll.height}}, thumb);
  }
  if (m->max_offset.x > 0) {
    const Point start{p.x, p.y + h - bar};
    list.fill_rect({start, {w, bar}}, track);
    list.fill_rect({start, {w*w/m->scroll.width, bar}}, thumb);
  }
}

inline void capture(std::ostream& out, cgpui::Element& tree, const cgpui::Element& host) {
  cgpui::PaintList list;
  tree.paint(list);
  out << '|';
  overlay(list, host, out);
  out << '|';
  visual_detail::stream(out, list);
}

} // namespace flex_wpt::scroll_detail
