#pragma once

#include "flex_wpt_figure_ink.hpp"
#include "flex_wpt_self_ink.hpp"
#include "flex_wpt_row_ink.hpp"
#include "flex_wpt_relayout.hpp"
#include "flex_wpt_symbol_pixels.hpp"

namespace flex_wpt::panel_detail {

inline std::string symbol_panel(std::istream& in) {
  using namespace cgpui;
  bool mutate;
  std::string data;
  if (!(in >> mutate >> data) || data.size() > 2048) throw std::runtime_error("invalid SVG input");
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  const bool label = nodes.size() == 5;
  if (!label && nodes.size() != 2) throw std::runtime_error("invalid SVG tree");
  const auto index = label ? 3 : 1;
  auto& icon = dynamic_cast<ImageElement&>(*nodes[index]);
  icon.set_source(svg_image_source(icon.asset().id, icon.asset().logical_size, css_detail::decode(data)));
  const auto first = tree->layout(input).size;
  const auto initial = icon.layout_bounds().value().size;
  auto size = first;
  if (mutate) {
    const auto changed = parent_constraints(in);
    nodes.clear();
    update_node(in, *tree, nodes, 0);
    if (nodes.at(index) != &icon) throw std::runtime_error("replaced retained SVG");
    size = tree->layout(changed).size;
  }
  PaintList list;
  const auto layout = dump_bounds(nodes);
  if (!label) {
    // The min/max probe measures only the atomic inline box. Paint the
    // surrounding block's border and put the icon inside its content box.
    Style style;
    style.border_width = {1, 1, 1, 1};
    style.border_color = color(in).value();
    StyledElement wrapper(style);
    wrapper.place_layout({{}, {size.width+2, size.height+2}});
    wrapper.paint(list);
    tree->place_layout({{1, 1}, size});
  }
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << mutate << ' ' << initial.width << ' ' << initial.height << ' ';
  std::ostringstream draws;
  figure_commands(draws, list, nodes);
  const auto paint = draws.str();
  out << layout << paint.substr(paint.find('|'));
  symbol_pixels(out, list, icon);
  if (label) {
    const auto atlas = row_ink::glyph(in);
    in.clear();
    in.seekg(start);
    int count;
    for (int i = 0; i < 4; ++i) (void)read_box(in, i, i != 0, count);
    const auto b = read_box(in, 4, 1, count);
    PaintList text;
    self_label(text, b, nodes.back()->layout_bounds().value());
    out << '|';
    visual_detail::stream(out, text);
    out << '|' << atlas;
  } else if (!(in >> std::ws).eof()) throw std::runtime_error("extra intrinsic SVG fields");
  return out.str();
}

} // namespace flex_wpt::panel_detail
