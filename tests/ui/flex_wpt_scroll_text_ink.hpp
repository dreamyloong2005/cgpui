#pragma once

#include "flex_wpt_relayout.hpp"
#include "grid_wpt_glyphs.hpp"
#include "cgpui/renderer/planning/clip_scissor.hpp"

namespace flex_wpt::panel_detail {

inline void scroll_commands(std::ostream& out, const cgpui::PaintList& list) {
  using namespace cgpui;
  GlyphCache cache;
  out << '|' << list.commands().size();
  for (const auto& cmd : list.commands()) {
    if (cmd.metadata != PaintMetadata{} || cmd.clip_stack.truncated)
      throw std::runtime_error("unsupported scrolling transform");
    if (cmd.clip_rect) {
      const auto view = resolve_clip_stack_scissor({800, 600}, cmd.clip_rect, cmd.clip_stack);
      const auto& s = view.scissor;
      if (view.visible) out << " C " << s.x << ' ' << s.y << ' ' << s.width << ' ' << s.height;
      else out << " C 0 0 0 0";
    } else out << " U";
    if (cmd.kind == PaintCommandKind::text) {
      out << ' ';
      grid_wpt::paint_glyphs(out, cmd.text, cache);
    } else if (cmd.kind == PaintCommandKind::solid_rect && cmd.solid_rect.color.a == 1) {
      const auto& fill = cmd.solid_rect;
      out << " R " << fill.rect.origin.x << ' ' << fill.rect.origin.y << ' '
          << fill.rect.size.width << ' ' << fill.rect.size.height;
      for (auto v : {fill.color.r, fill.color.g, fill.color.b}) out << ' ' << std::lround(v * 255);
    } else throw std::runtime_error("invalid scroll text paint");
  }
}

inline std::string scroll_text_panel(std::istream& in) {
  using namespace cgpui;
  int steps;
  if (!(in >> steps) || (steps != 0 && steps != 1)) throw std::runtime_error("invalid scroll steps");
  auto input = parent_constraints(in);
  auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (steps) {
    (void)tree->layout(input);
    input = parent_constraints(in);
    start = in.tellg();
    nodes.clear();
    update_node(in, *tree, nodes, 0);
  }
  in.seekg(start);
  int count;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const auto b = read_box(in, i, i != 0, count);
    if (b.text.values.empty()) continue;
    if (count || !b.text.get("text_em")) throw std::runtime_error("invalid scroll label");
    auto text = measured_text(b.text);
    text.values["paint_label"] = 1;
    dynamic_cast<grid_wpt::AhemBox&>(*nodes[i]).replace_text(std::move(text));
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra scroll text fields");
  (void)tree->layout(input);
  PaintList list;
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << steps << ' ' << dump_bounds(nodes);
  scroll_commands(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail
