#pragma once

#include "flex_wpt_panel_item.hpp"
#include "flex_wpt_paint_box.hpp"
#include "grid_wpt_glyphs.hpp"

namespace flex_wpt::panel_detail {

inline void document_fill(std::istream& in, cgpui::Element& node, bool edge = false) {
  using namespace cgpui;
  const auto brush = [&](Style s) {
    s.background_color = color(in).value();
    if (edge) s.border_color = color(in).value();
    return s;
  };
  if (auto* flex = dynamic_cast<FlexElement*>(&node)) flex->set_box_style(brush(flex->box_style()));
  else {
    auto& block = dynamic_cast<StyledElement&>(node);
    block.set_box_style(brush(block.style()));
  }
}

inline void document_rect(std::ostream& out, cgpui::Rect rect, cgpui::Color color, float border = 0) {
  const auto [p, size] = rect;
  const auto rgb = box_rgb(color);
  if (border) out << " B " << border;
  else out << " R";
  out << ' ' << p.x << ' ' << p.y << ' ' << size.width << ' ' << size.height << ' '
      << (rgb >> 16) << ' ' << ((rgb >> 8) & 255) << ' ' << (rgb & 255);
}

// Empty src-less frames have a transparent child document. Verify both
// intrinsic assets and every clip; only their own painted backgrounds show.
inline void frame_stream(std::ostream& out, const cgpui::PaintList& list,
                         const std::vector<cgpui::Element*>& nodes) {
  using namespace cgpui;
  const auto cmds = list.commands();
  if (nodes.size() != 3 || cmds.size() != 4) throw std::runtime_error("missing iframe paint");
  out << 2;
  std::ostringstream images;
  images << std::setprecision(9);
  for (int i = 0; i < 2; ++i) {
    const auto& source = dynamic_cast<const ImageElement&>(*nodes[i+1]).asset();
    const auto& bg = cmds[2*i];
    const auto& draw = cmds[2*i+1];
    const auto& image = draw.image;
    if (bg.kind != PaintCommandKind::solid_rect || draw.kind != PaintCommandKind::image ||
        image.tint || image.source_rect || image.asset.id != source.id ||
        bg.metadata != PaintMetadata{} || draw.metadata != PaintMetadata{} ||
        bg.clip_stack.truncated || draw.clip_stack.truncated)
      throw std::runtime_error("invalid frame surface");
    document_rect(out, bg.solid_rect.rect, bg.solid_rect.color);
    images << image.asset.id.value << ' ' << image.asset.logical_size.width << ' ' << image.asset.logical_size.height;
    for (const auto& [p, s] : {bg.clip_rect.value(), image.bounds, draw.clip_rect.value()})
      images << ' ' << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height;
    images << ' ';
  }
  out << '|' << images.str();
}

inline void input_stream(std::ostream& out, const cgpui::PaintList& list, const Editor& editor) {
  using namespace cgpui;
  const auto cmds = list.commands();
  if (cmds.size() != 4 || cmds[0].kind != PaintCommandKind::text ||
      cmds[1].kind != PaintCommandKind::rounded_rect || cmds[2].kind != PaintCommandKind::text ||
      cmds[3].kind != PaintCommandKind::text_caret)
    throw std::runtime_error("missing native editor paint");
  for (const auto& cmd : cmds)
    if (cmd.clip_rect || cmd.metadata != PaintMetadata{}) throw std::runtime_error("invalid editor transform");
  const auto& field = cmds[1].rounded_rect;
  const auto& radius = field.radius;
  if (!field.fill_enabled || !field.border_color || !(field.border_width > 0) ||
      radius.top_left || radius.top_right || radius.bottom_right || radius.bottom_left)
    throw std::runtime_error("unexpected editor decoration");
  GlyphCache cache;
  out << "5 ";
  grid_wpt::paint_glyphs(out, cmds[0].text, cache);
  document_rect(out, field.rect, field.color);
  document_rect(out, field.rect, *field.border_color, field.border_width);
  out << ' ';
  grid_wpt::paint_glyphs(out, cmds[2].text, cache);
  document_rect(out, cmds[3].text_caret.rect, cmds[3].text_caret.color);
  const auto box = editor.layout_bounds().value();
  out << '|' << box.origin.y + editor.grid_baseline(box.size, {}, false, false).value();
  for (int i : {0, 2}) {
    const auto& text = cmds[i].text;
    const auto& first = text.glyphs.front();
    out << ' ' << text.bounds.origin.x << ' ' << text.bounds.origin.y << ' '
        << first.device_origin.y + first.device_baseline;
  }
}

} // namespace flex_wpt::panel_detail
