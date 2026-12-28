#pragma once

#include "flex_wpt_position_draw.hpp"
#include "flex_wpt_position_history.hpp"
#include "flex_wpt_relayout.hpp"

namespace flex_wpt {
namespace position_detail {

inline std::optional<cgpui::Color> color(std::istream& in) {
  int rgb;
  if (!(in >> rgb) || rgb < -1 || rgb > 0xffffff) throw std::runtime_error("invalid position color");
  if (rgb < 0) return {};
  return cgpui::rgb(rgb >> 16, (rgb >> 8) & 255, rgb & 255);
}

inline void decorate(cgpui::Element* node, std::istream& in) {
  using namespace cgpui;
  auto* flex = dynamic_cast<FlexElement*>(node);
  auto* box = dynamic_cast<StyledElement*>(node);
  if (!flex && !box) throw std::runtime_error("unsupported positioning subject");
  auto style = flex ? flex->box_style() : box->style();
  style.background_color = color(in);
  style.border_color = color(in);
  if (!(in >> style.opacity) || !(style.opacity > 0 && style.opacity <= 1))
    throw std::runtime_error("invalid positioning opacity");
  if (flex) flex->set_box_style(style);
  else box->set_box_style(style);
}

} // namespace position_detail

inline std::string position_query(std::string_view request) {
  using namespace cgpui;
  std::istringstream in{std::string(request)};
  std::string mode;
  in >> mode;
  if (mode == "history") return position_detail::history(in);
  if (mode != "layout" && mode != "relayout")
    throw std::runtime_error("invalid position request");
  auto input = parent_constraints(in);
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (mode == "relayout") {
    (void)tree->layout(input);
    input = parent_constraints(in);
    nodes.clear();
    update_node(in, *tree, nodes, 0);
  }
  for (auto* node : nodes) position_detail::decorate(node, in);
  PaintList list;
  int underlay;
  if (!(in >> underlay) || underlay < 0 || underlay > 1)
    throw std::runtime_error("invalid background count");
  if (underlay) {
    Size size;
    if (!(in >> size.width >> size.height) || !(size.width > 0 && size.height > 0))
      throw std::runtime_error("invalid background extent");
    list.fill_rect({{}, size}, position_detail::color(in).value());
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra positioning fields");
  (void)tree->layout(input);
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| " << list.commands().size();
  for (const auto& cmd : list.commands()) position_detail::draw(out, cmd);
  return out.str();
}

} // namespace flex_wpt
