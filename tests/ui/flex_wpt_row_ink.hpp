#pragma once
#include "flex_wpt_boxes.hpp"
#include "flex_wpt_visual_ink.hpp"
namespace flex_wpt::row_ink {

// Shape one unpositioned word, or one intact anonymous ASCII phrase.
inline std::string glyph(std::istream& in) {
  using namespace cgpui;
  int count;
  const auto b = read_box(in, 0, 0, count);
  std::string mode;
  if (count || !b.measure_text || ((in >> mode) &&
      ((mode != "atlas" && mode != "metrics" && mode != "spacing" && mode != "phrase") ||
       !(in >> std::ws).eof())))
    throw std::runtime_error("invalid isolated word");
  const auto text = measured_text(b.text);
  if (text.values.contains("word_1") && mode != "phrase") throw std::runtime_error("multiple words");
  const grid_wpt::PaintLabel face(text);
  PaintList list;
  list.fill_text({{}, face.measure(face.text).logical_size}, rgb(0, 0, 0), face.text, face.font, face.em);
  if (list.commands().size() != 1) throw std::runtime_error("missing native word");
  std::ostringstream out;
  out << std::setprecision(9);
  if (mode.empty()) visual_detail::stream(out, list);
  else {
    auto word = list.commands().front().text;
    if (mode == "spacing" || mode == "phrase") out << text.get("space_width") << ' ';
    if (mode != "atlas") out << word.bounds.size.width << ' ' << word.bounds.size.height << ' ';
    out << "atlas " << word.glyphs.size();
    for (const auto& g : word.glyphs)
      out << ' ' << g.device_origin.x << ' ' << g.device_origin.y + g.device_baseline;
    GlyphCache cache;
    for (int i = 0; i < 4; ++i) {
      for (auto& g : word.glyphs) g.device_origin = {float(i)/4, -g.device_baseline};
      out << ' ';
      grid_wpt::paint_glyphs(out, word, cache);
    }
  }
  return out.str();
}
// Each nonoverlapping label has normal line-height. Baselines include margin and padding.
inline void draw(cgpui::PaintList& list, const cgpui::Element& child, const Box& b,
                 cgpui::Color ink = cgpui::rgb(0, 0, 0)) {
  using namespace cgpui;
  const auto& node = dynamic_cast<const grid_wpt::AhemBox&>(child);
  const auto rect = node.layout_bounds().value();
  const auto text = measured_text(b.text);
  if (text.values.contains("word_1")) throw std::runtime_error("multiple words");
  const grid_wpt::PaintLabel face(text);
  const auto label = face.measure(face.text);
  const auto baseline = node.grid_baseline(rect.size, {}, false, false).value();
  const auto& p = b.style.padding;
  const auto x = rect.origin.x + (b.css.rtl ? rect.size.width - p.right - label.logical_size.width : p.left);
  const auto y = rect.origin.y + baseline - b.style.margin.top - label.line_metrics.baseline;
  list.fill_text({{x, y}, label.logical_size}, ink, face.text, face.font, face.em);
}
} // namespace flex_wpt::row_ink
