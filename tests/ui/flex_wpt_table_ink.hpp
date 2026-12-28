#pragma once

#include "flex_wpt_paint.hpp"
#include "flex_wpt_position_draw.hpp"
#include "grid_wpt_glyphs.hpp"

namespace flex_wpt::panel_detail {

// The same measured table text paints through its cell's clip and stack.
inline void table_brushes(std::istream& in, const std::vector<cgpui::Element*>& nodes) {
  std::vector<Box> boxes;
  int children;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i != 0, children));
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    paint_style(*nodes[i], in);
    int ink;
    if (!(in >> ink) || ink < -1 || ink > 0xffffff) throw std::runtime_error("invalid table ink");
    if (ink == -1) continue;
    auto& b = boxes[i].text;
    if (!b.get("text_em") || b.get("text_nbsp")) throw std::runtime_error("invalid table label metrics");
    b.values["paint_label"] = 1;
    b.values["ink_r"] = static_cast<float>(ink >> 16);
    b.values["ink_g"] = static_cast<float>((ink >> 8) & 255);
    b.values["ink_b"] = static_cast<float>(ink & 255);
    dynamic_cast<grid_wpt::AhemBox&>(*nodes[i]).replace_text(measured_text(b));
  }
}

inline float table_root(std::istream& in, std::ostream& out, bool caption, float top) {
  using namespace cgpui;
  float gap;
  if (!(in >> gap) || !(gap >= 0 && gap < 1024)) throw std::runtime_error("invalid table panel gap");
  const int steps = paint_steps(in);
  auto input = parent_constraints(in);
  auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  for (int i = 0; i < steps; ++i) {
    (void)tree->layout(input);
    input = parent_constraints(in);
    start = in.tellg();
    nodes.clear();
    update_node(in, *tree, nodes, 0);
  }
  if (nodes.empty() || nodes.size() > 128) throw std::runtime_error("invalid table panel");
  in.seekg(start);
  table_brushes(in, nodes);
  const auto size = tree->layout(input).size;
  out << steps << ' ' << dump_bounds(nodes) << '|';
  tree->place_layout({{0, top}, size});
  // Keep a preceding caption's place in the surrounding block's stacking
  // context. Its identical content is excluded from both panel captures.
  StyledElement body(Style{});
  if (caption) body.children().push_back(std::make_unique<StyledElement>(Style{}));
  body.children().push_back(std::move(tree));
  PaintList list;
  body.paint(list);
  out << list.commands().size();
  GlyphCache cache;
  for (const auto& cmd : list.commands()) {
    if (cmd.metadata != PaintMetadata{} || cmd.clip_stack.truncated)
      throw std::runtime_error("invalid table paint composition");
    out << ';';
    if (cmd.clip_rect) {
      const auto [p, s] = *cmd.clip_rect;
      out << "C " << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << ' ';
    }
    if (cmd.kind == PaintCommandKind::text) grid_wpt::paint_glyphs(out, cmd.text, cache);
    else if (cmd.kind == PaintCommandKind::solid_rect) {
      const auto [p, s] = cmd.solid_rect.rect;
      out << "R " << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << ' '
          << box_rgb(cmd.solid_rect.color) << " 0 -1 1";
    } else {
      out << 'R';
      position_detail::draw(out, cmd);
    }
  }
  out << '|';
  return top + size.height + gap;
}

inline std::string table_panel(std::istream& in) {
  int count;
  bool caption;
  if (!(in >> count >> caption) || count < 1 || count > 32) throw std::runtime_error("invalid table roots");
  std::ostringstream out;
  out << std::setprecision(9);
  float top = 0;
  for (int i = 0; i < count; ++i) top = table_root(in, out, caption && !i, top);
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra table input");
  return out.str();
}

} // namespace flex_wpt::panel_detail
