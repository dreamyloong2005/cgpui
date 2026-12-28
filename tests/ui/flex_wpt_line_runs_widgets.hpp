#pragma once

#include "flex_wpt_forms_ink.hpp"

namespace flex_wpt::panel_detail {

// An intrinsic HTML radio is one em including its theme stroke. Apply the
// ink to the placed indicator, so the stroke cannot inflate the Flex basis.
inline void decorate_radio(cgpui::ToggleControlElement& widget) {
  using namespace cgpui;
  auto& indicator = dynamic_cast<StyledElement&>(*widget.child());
  Box skin;
  skin.style = indicator.style();
  skin.radio = widget.kind() == ToggleControlKind::radio;
  skin.toggle_em = skin.style.preferred_size.width;
  if (!skin.radio || !skin.toggle_em) throw std::runtime_error("invalid radio indicator");
  indicator.set_box_style(form_skin(skin).style);
}

// The live Flex row and its separately floated controls share the idle
// input theme. Keep the radio's rounded stroke and the real text glyphs.
inline void floated_widgets(std::ostream& out, const cgpui::PaintList& list,
                            const std::vector<cgpui::Element*>& nodes) {
  using namespace cgpui;
  const auto* radio = dynamic_cast<const ToggleControlElement*>(nodes.back());
  const bool has_text = dynamic_cast<const InputControl*>(nodes[nodes.size() == 1 ? 0 : 1]) != nullptr;
  if (nodes.size() != 1 && !(radio && has_text && nodes.size() == 3))
    throw std::runtime_error("unexpected floated controls");
  const auto cmds = list.commands();
  if (cmds.size() != static_cast<std::size_t>(3*has_text + (radio != nullptr)))
    throw std::runtime_error("missing input commands");
  for (const auto& cmd : cmds)
    if (cmd.clip_rect || cmd.clip_stack.truncated || cmd.metadata != PaintMetadata{})
      throw std::runtime_error("unexpected float transform");
  out << "widgets ";
  if (has_text) {
    if (cmds[0].kind != PaintCommandKind::solid_rect || cmds[1].kind != PaintCommandKind::text ||
        cmds[2].kind != PaintCommandKind::text_caret)
      throw std::runtime_error("missing idle input run");
    const auto [p, s] = cmds[0].solid_rect.rect;
    out << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << ' '
        << box_rgb(cmds[0].solid_rect.color) << ' ';
    GlyphCache cache;
    grid_wpt::paint_glyphs(out, cmds[1].text, cache);
  }
  out << ';';
  if (radio) {
    if (cmds.back().kind != PaintCommandKind::rounded_rect)
      throw std::runtime_error("missing radio");
    const auto& r = cmds.back().rounded_rect;
    if (!r.fill_enabled || !r.border_color) throw std::runtime_error("missing radio fill or stroke");
    PaintList isolated;
    isolated.fill_stroked_rounded_rect(r.rect, r.color, r.radius, *r.border_color, r.border_width);
    form_indicator(out, isolated, *radio);
  }
}

} // namespace flex_wpt::panel_detail
