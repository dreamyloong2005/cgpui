#pragma once

#include "flex_wpt_self_ink.hpp"
#include "flex_wpt_paint_box.hpp"

namespace flex_wpt::panel_detail {

inline void sizing_shape(std::ostream& out, const cgpui::PaintCommand& cmd) {
  using namespace cgpui;
  const auto& box = cmd.rounded_rect;
  if (cmd.kind == PaintCommandKind::rounded_rect && box.radius.top_left) {
    const auto [p, size] = box.rect;
    const auto r = box.radius;
    if (cmd.clip_rect || cmd.clip_stack.full_depth || cmd.metadata != PaintMetadata{} ||
        box.fill_enabled || !box.border_color || r.top_left != r.bottom_left ||
        r.top_right != r.top_left || r.bottom_right != r.top_left)
      throw std::runtime_error("invalid sizing ring");
    out << ' ' << p.x << ' ' << p.y << ' ' << size.width << ' ' << size.height
        << " O " << r.top_left << ' ' << box.border_width << ' ' << box_rgb(*box.border_color);
  } else if (!write_stroke(out, cmd)) {
    if (cmd.kind != PaintCommandKind::solid_rect) throw std::runtime_error("invalid sizing brush");
    const auto [p, size] = cmd.solid_rect.rect;
    out << ' ' << p.x << ' ' << p.y << ' ' << size.width << ' ' << size.height
        << " R " << box_rgb(cmd.solid_rect.color);
  }
}

inline std::string sizing_panel(std::istringstream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.size() < 2 || nodes.size() > 32) throw std::runtime_error("invalid sizing panel");
  in.seekg(start);
  std::vector<Box> boxes;
  int count;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i != 0, count));
  (void)tree->layout(input);
  PaintList list;
  for (auto* node : nodes) {
    int percent;
    if (!(in >> percent) || percent < 0 || percent > 50) throw std::runtime_error("invalid radius");
    if (!percent) continue;
    auto& row = dynamic_cast<FlexElement&>(*node);
    const auto size = row.layout_bounds().value().size;
    if (size.width != size.height) throw std::runtime_error("expected a circular box");
    auto style = row.box_style();
    style.border_radius = BorderRadii::all(size.width * percent / 100);
    row.set_box_style(style);
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra sizing fields");
  tree->paint(list);
  // Ahem runs are already painted by the tree. Native atlas labels must
  // wrap inside the content edge, after subtracting both border and padding.
  const bool clip = boxes.front().style.overflow == Overflow::hidden;
  if (clip) list.push_clip(nodes.front()->layout_bounds().value());
  for (std::size_t i = 1; i < nodes.size(); ++i) {
    const auto& b = boxes[i];
    if (b.style.overflow == Overflow::hidden && !b.text.get("text_em"))
      throw std::runtime_error("unmodeled inner sizing clip");
    if (!b.text.get("text_em")) continue;
    const auto rect = nodes[i]->layout_bounds().value();
    if (b.style.overflow == Overflow::hidden) list.push_clip(rect);
    self_label(list, b, rect);
    if (b.style.overflow == Overflow::hidden) list.pop_clip();
  }
  if (clip) list.pop_clip();
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| " << list.commands().size();
  GlyphCache cache;
  for (const auto& cmd : list.commands()) {
    if (cmd.metadata != PaintMetadata{} || cmd.clip_stack.truncated)
      throw std::runtime_error("unexpected sizing composition");
    out << ' ' << cmd.clip_rect.has_value();
    if (cmd.clip_rect) {
      const auto [p, s] = *cmd.clip_rect;
      out << ' ' << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height;
    }
    if (cmd.kind == PaintCommandKind::text) {
      out << ' ';
      grid_wpt::paint_glyphs(out, cmd.text, cache);
    } else {
      out << " S";
      sizing_shape(out, cmd);
    }
  }
  return out.str();
}

} // namespace flex_wpt::panel_detail
