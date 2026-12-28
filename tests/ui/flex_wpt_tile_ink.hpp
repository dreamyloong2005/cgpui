#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt::panel_detail {

struct TileLabel {
  std::optional<cgpui::Color> color;
  bool center;

  static TileLabel read(std::istream& in, std::optional<cgpui::Color> ink, const Box& b) {
    bool center;
    if (!(in >> center) || ink.has_value() == b.text.values.empty() || (center && !ink))
      throw std::runtime_error("invalid tile text");
    return {ink, center};
  }

  // The layout node resolves its own baseline and used width. The CSS
  // line box starts inside the border, unlike the tile's physical rect.
  void draw(cgpui::PaintList& list, const cgpui::Element& item, const Box& b) const {
    if (!color) return;
    const auto& node = dynamic_cast<const grid_wpt::AhemBox&>(item);
    const auto rect = node.layout_bounds().value();
    const grid_wpt::PaintLabel face(measured_text(b.text));
    if (face.text.size() != 1 || face.text[0] < '1' || face.text[0] > '9')
      throw std::runtime_error("expected one digit");
    const auto text = face.measure(face.text);
    const auto& border = b.style.border_width;
    const auto free = rect.size.width - border.left - border.right - text.logical_size.width;
    const auto x = rect.origin.x + border.left + (center ? free / 2 : 0);
    const auto y = rect.origin.y + border.top + node.grid_baseline(rect.size, {}, false, false).value()
                 - text.line_metrics.baseline;
    list.fill_text({{x, y}, text.logical_size}, *color, face.text, face.font, face.em);
  }
};

} // namespace flex_wpt::panel_detail
