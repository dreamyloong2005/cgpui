#pragma once

#include "flex_wpt_boxes.hpp"
#include "flex_wpt_print_draw.hpp"
#include "cgpui/ui/flex_fragment_paint.hpp"

namespace flex_wpt {

inline std::string print_query(std::string_view request) {
  std::istringstream in{std::string(request)};
  std::string mode;
  int color = -1;
  if (!(in >> mode) || (mode != "image" && mode != "solid"))
    throw std::runtime_error("bad print mode");
  const bool image = mode == "image";
  if (!image && (!(in >> color) || color < 0 || color > 0xffffff))
    throw std::runtime_error("bad print color");
  float width, height, margin;
  std::size_t index;
  if (!(in >> width >> height >> margin >> index) || !(width > 0 && height > 0 && margin >= 0))
    throw std::runtime_error("bad print parameters");
  const auto input = parent_constraints(in);
  std::vector<cgpui::Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (!(in >> std::ws).eof() || index >= nodes.size() || !nodes[index])
    throw std::runtime_error("invalid print tree");
  if (!image) {
    auto& box = dynamic_cast<cgpui::StyledElement&>(*nodes[index]);
    auto style = box.style();
    style.background_color = cgpui::rgb(color >> 16, (color >> 8) & 255, color & 255);
    box.set_box_style(style);
  }
  (void)tree->layout(input);
  const auto& root = dynamic_cast<const cgpui::FlexElement&>(*tree);
  const cgpui::Rect sheet{{margin, margin}, {width, height}};
  const auto page = image ? width : height;
  const auto flow = cgpui::flex_fragment_flow(root, page, page);
  if (!flow || !flow->page_count || flow->page_count > (image ? 16u : 128u))
    throw std::runtime_error("invalid print pagination");
  std::ostringstream out;
  out << std::setprecision(9);
  for (std::size_t i = 0; i < flow->page_count; ++i) {
    cgpui::PaintList list;
    const auto result = cgpui::paint_flex_fragment(root, list, sheet, page, i);
    if (!result) throw std::runtime_error(result.error().message);
    print_draw(out, root, *nodes[index], list, image, i == 0);
  }
  return out.str();
}

} // namespace flex_wpt
