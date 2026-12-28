#pragma once

#include "flex_wpt_paint.hpp"

namespace flex_wpt {

// Resolve the declaration in the same cascade as the list's UA display.
// A rejected display must select the document block formatter, not Flex.
inline cgpui::AnyElement list_subject(std::istream& in, cgpui::LayoutInput input) {
  using namespace cgpui;
  const auto start = in.tellg();
  std::string encoded;
  if (!(in >> encoded)) throw std::runtime_error("missing list declaration");
  const auto source = css_detail::decode(encoded);
  const FlexCssRule rule[]{{source}};
  const auto display = css_detail::checked(flex_computed_value(rule, "display"));
  if (display != "flex" && display != "block") throw std::runtime_error("unsupported list display");
  in.seekg(start);
  std::vector<Element*> nodes;
  auto list = read_node(in, nodes, display == "flex" ? 0 : 1);
  for (auto* node : nodes) {
    paint_style(*node, in);
    // The source adapter accepts only solid black borders.
    if (auto* block = dynamic_cast<StyledElement*>(node))
      block->set_box_style(block->style().with_border_color(rgb(0, 0, 0)));
    else if (auto* row = dynamic_cast<FlexElement*>(node))
      row->set_box_style(row->box_style().with_border_color(rgb(0, 0, 0)));
  }
  if (display == "flex") return list;
  const auto width = input.constraints.max_size.width;
  if (!std::isfinite(width) || width <= 0) throw std::runtime_error("missing document width");
  auto host = std::make_unique<DocumentBlock>(width, 0, false);
  list->set_flex_item({.grow=1});
  host->append_flow(std::move(list), false);
  return host;
}

inline std::string list_border(const cgpui::RoundedRect& box) {
  const auto& c = box.border_color;
  const auto& r = box.radius;
  if (!box.fill_enabled || !c || c->r || c->g || c->b || c->a != 1 ||
      r.top_left || r.top_right || r.bottom_left || r.bottom_right ||
      !(box.border_width > 0 && box.border_width <= 1024) || box.border_width != std::floor(box.border_width))
    throw std::runtime_error("invalid solid list border");
  return "#" + std::to_string(static_cast<int>(box.border_width));
}

} // namespace flex_wpt
