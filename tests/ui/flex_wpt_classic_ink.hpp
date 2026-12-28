#pragma once

#include "flex_wpt_self_ink.hpp"
#include <algorithm>

namespace flex_wpt::panel_detail {

inline void classic_background(std::ostream& out, const cgpui::PaintList& background) {
  using namespace cgpui;
  const auto commands = background.commands();
  if (std::none_of(commands.begin(), commands.end(), [](const auto& cmd) { return cmd.clip_rect.has_value(); }))
    return visual_detail::stream(out, background);
  // The object fallback host has only opaque fills. Its own background
  // is clipped to the same rectangle; no pixels may be discarded here.
  PaintList fills;
  for (const auto& cmd : commands) {
    if (cmd.kind != PaintCommandKind::solid_rect || cmd.metadata != PaintMetadata{} || cmd.clip_stack.truncated)
      throw std::runtime_error("unsupported clipped panel");
    const auto& r = cmd.solid_rect.rect;
    if (cmd.clip_rect) {
      const auto [p, s] = *cmd.clip_rect;
      if (r.origin.x < p.x || r.origin.y < p.y || r.origin.x+r.size.width > p.x+s.width ||
          r.origin.y+r.size.height > p.y+s.height)
        throw std::runtime_error("clipped classic fill");
    }
    fills.fill_rect(r, cmd.solid_rect.color);
  }
  visual_detail::stream(out, fills);
}

// Keep the original nested tree and expose its own painted boxes, not
// independent rectangles synthesized from the layout report.
inline std::string classic_panel(std::istringstream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.empty() || nodes.size() > 64) throw std::runtime_error("invalid classic panel");
  in.seekg(start);
  std::vector<Box> boxes;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int count;
    boxes.push_back(read_box(in, i, i != 0, count));
  }
  const auto brush = [&](Style s) {
    s.background_color = color(in);
    s.border_color = color(in);
    return s;
  };
  for (auto* node : nodes) {
    if (auto* row = dynamic_cast<FlexElement*>(node)) row->set_box_style(brush(row->box_style()));
    else {
      auto& block = dynamic_cast<StyledElement&>(*node);
      block.set_box_style(brush(block.style()));
    }
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra classic fields");
  (void)tree->layout(input);
  PaintList background, labels;
  tree->paint(background);
  // In-flow, nonoverlapping labels only. Preserve the native scissor for
  // clipped fallback text and never place collapsed or zero-sized runs.
  for (std::size_t i = 1; i < nodes.size(); ++i) {
    const auto& b = boxes[i];
    if (!b.text.get("text_em") || nodes[i]->flex_item().collapsed) continue;
    const auto rect = nodes[i]->layout_bounds().value();
    if (rect.size.width <= 0 || rect.size.height <= 0) throw std::runtime_error("empty classic word");
    const bool clip = b.style.overflow == Overflow::hidden;
    if (clip) labels.push_clip(rect);
    self_label(labels, b, rect);
    if (clip) labels.pop_clip();
  }
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| ";
  classic_background(out, background);
  out << "| " << labels.commands().size();
  GlyphCache cache;
  for (const auto& cmd : labels.commands()) {
    if (cmd.kind != PaintCommandKind::text || cmd.metadata != PaintMetadata{})
      throw std::runtime_error("unsupported classic foreground");
    out << ' ' << static_cast<int>(cmd.clip_rect.has_value()) << ' ';
    grid_wpt::paint_glyphs(out, cmd.text, cache, false, cmd.clip_rect);
  }
  return out.str();
}

} // namespace flex_wpt::panel_detail
