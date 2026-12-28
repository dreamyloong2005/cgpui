#pragma once

#include "flex_wpt_glyph_paint.hpp"
#include "flex_wpt_paint_bands.hpp"
#include "flex_wpt_paint_box.hpp"
#include "flex_wpt_paint_image.hpp"

namespace flex_wpt {

inline void paint_style(cgpui::Element& node, std::istream& in) {
  using namespace cgpui;
  int rgb, z, position;
  bool clipped;
  if (!(in >> rgb >> z >> position >> clipped) || rgb < -1 || rgb > 0xffffff || position < 0 || position > 2)
    throw std::runtime_error("invalid paint fields");
  if ((dynamic_cast<LabelElement*>(&node) || dynamic_cast<ImageElement*>(&node)) &&
      rgb == -1 && !z && !position && !clipped) return;
  auto placement = node.grid_placement();
  placement.stack_level_zero = position != 0;
  placement.relative_container = position == 2;
  node.set_grid_placement(placement);
  node.set_z_index(z);
  const auto decorate = [&](Style style) {
    style.z_index = z;
    if (rgb >= 0) style.background_color = Color{(rgb >> 16) / 255.f,
        ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, 1.f};
    if (clipped) style.overflow = Overflow::hidden;
    return style;
  };
  if (auto* flex = dynamic_cast<FlexElement*>(&node)) {
    flex->set_box_style(decorate(flex->box_style()));
  } else {
    auto& box = dynamic_cast<StyledElement&>(node);
    box.set_box_style(decorate(box.style()));
  }
}

inline std::string paint_query(std::string_view request) {
  using namespace cgpui;
  std::istringstream in{std::string(request)};
  const auto mode = box_stream(in);
  const int steps = paint_steps(in);
  auto input = parent_constraints(in);
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  for (int i = 0; i < steps; ++i) {
    (void)tree->layout(input);
    input = parent_constraints(in);
    nodes.clear();
    update_node(in, *tree, nodes, 0);
  }
  for (auto* node : nodes) paint_style(*node, in);
  const auto size = tree->layout(input).size;
  PaintList list;
  tree->paint(list);
  auto commands = list.commands();
  std::vector<PaintCommand> expanded;
  if (mode == BoxStream::observed && !(in >> std::ws).eof()) {
    expanded = band_draws(in, nodes, commands);
    commands = expanded;
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra paint fields");
  std::ostringstream out;
  if (mode == BoxStream::observed) out << steps << ' ';
  if (mode != BoxStream::ordinary) out << dump_bounds(nodes) << '|';
  out << std::setprecision(9) << size.width << ' ' << size.height << ' ' << commands.size();
  const auto rect = [&](Rect r) {
    out << ' ' << r.origin.x << ' ' << r.origin.y << ' ' << r.size.width << ' ' << r.size.height;
  };
  for (const auto& cmd : commands) {
    if (mode == BoxStream::ordinary || (!write_stroke(out, cmd) && !write_bitmap(out, cmd, nodes))) {
      const auto fill = solid_ink(cmd);
      rect(fill.rect);
      out << ' ' << box_rgb(fill.color);
    }
    out << ' ' << cmd.clip_rect.has_value();
    if (cmd.clip_rect) rect(*cmd.clip_rect);
  }
  return out.str();
}

} // namespace flex_wpt
