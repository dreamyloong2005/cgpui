#pragma once

#include "flex_wpt_form_labels.hpp"

namespace flex_wpt::panel_detail {

// HTML's rendered legend cuts the top edge of the fieldset. The CGPUI
// fieldset tree without a legend has no such decoration. For this simple
// single-word host use the same two native runs as its sizing adapter.
inline void form_legend(cgpui::PaintList& list, const cgpui::Element& field, const Box& box) {
  using namespace cgpui;
  const auto& data = box.form.data;
  const auto [p, s] = field.layout_bounds().value();
  const auto em = data.get("group_em");
  const auto title = ascii_run(data, "group_legend_");
  const auto text = ascii_run(data, "group_content_");
  const FontDescriptor face{.family="Times New Roman"};
  const auto label = measure_text(title, face, em).logical_size;
  const auto content = measure_text(text, face, em).logical_size;
  const float x = p.x + 2 + .75f * em;
  const float top = p.y + std::max(0.f, (label.height - 2) / 2);
  const auto fg = box.style.foreground_color.value_or(rgb(0, 0, 0));
  // Two 1px bevels, shadow and highlight. Neither bevel covers the legend.
  for (int i : {0, 1}) {
    const float l = p.x+i, r = p.x+s.width-i, t = top+i, b = p.y+s.height-i;
    const auto a = i ? rgb(255,255,255) : rgb(128,128,128);
    const auto z = i ? rgb(128,128,128) : rgb(255,255,255);
    const auto end = x + label.width + 4;
    list.fill_rect({{l,t},{x-l,1}}, a);
    if (end < r) list.fill_rect({{end,t},{r-end,1}}, a);
    list.fill_rect({{l,t+1},{1,b-t-2}}, a);
    list.fill_rect({{r-1,t+1},{1,b-t-2}}, z);
    list.fill_rect({{l,b-1},{r-l,1}}, z);
  }
  list.fill_text({{x+2,p.y},label}, fg, title, face, em);
  list.fill_text({{x,p.y+std::max(2.f, label.height)+.35f*em},content}, fg, text, face, em);
}

} // namespace flex_wpt::panel_detail
