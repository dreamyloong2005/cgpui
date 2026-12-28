#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iomanip>
#include <limits>

namespace grid_wpt {

// Single-line inline flex reference: one unbreakable word and no item edges.
inline std::string overflow_flex(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "reftest" || !source.empty() || r.boxes.size() != 2 ||
      !r.boxes[1].get("paint_label") || r.boxes[1].values.contains("text_char_1"))
    throw std::runtime_error("expected one unbreakable flex glyph");
  const auto& root = r.boxes.front();
  auto style = style_for(root);
  const auto edge = style.border_width;
  const auto available = style.preferred_size;
  style.padding = edge;
  StyledElement frame(style);
  const auto size = frame.layout({}).size;
  PaintList list;
  frame.paint(list);
  Images images;
  std::size_t i = 1;
  auto word = build_item(r, i, images);
  const auto natural = word->layout({}).size;
  const bool clip = r.boxes[1].get("clip_word") != 0;
  if (clip == (root.get("cross_start") != 0) || natural.width <= available.width ||
      natural.height <= available.height)
    throw std::runtime_error("expected overflowing single-line flex content");
  // Separate the scroll container from its line for Flexbox baseline export (CSS Align §9.1).
  FlexElement flex(FlexStyle{.align_items=clip ? FlexAlign::stretch : FlexAlign::start, .inline_flex=true});
  flex.set_box_style(Style{.preferred_size=available});
  auto* label = word.get();
  auto item = std::make_unique<StyledElement>(Style{}, std::move(word));
  configure(*item, r.boxes[1], {});
  flex.append_child(std::move(item));
  (void)flex.layout({});
  const auto baseline = flex.block_baseline(false).value();
  const auto [origin, used] = flex.children()[0]->layout_bounds().value();
  (void)label->layout({.constraints = {used, used}});
  label->offset_layout({edge.left + origin.x, edge.top + origin.y});
  label->paint(list);
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << size.width << ' ' << size.height << ' ' << edge.top + baseline << " : " << paint_commands(list, images);
  return out.str();
}

} // namespace grid_wpt
