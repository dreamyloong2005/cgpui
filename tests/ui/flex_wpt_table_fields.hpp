#pragma once

#include "cgpui/ui/element_style_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace flex_wpt {

struct TableFields {
  int role = 0, rowspan = 1;
  float spacing = 0;
  bool fixed = false, series = false, spans = false;
  float em = 0, lines = 0;
  bool set(std::string_view key, float value) {
    if (key == "table_role" && value >= 1 && value <= 6 && std::floor(value) == value)
      role = static_cast<int>(value);
    else if (key == "table_spacing" && value >= 0) spacing = value;
    else if (key == "table_fixed" && value == 1) fixed = true;
    else if (key == "table_series" && value == 1) series = true;
    else if (key == "table_spans" && value == 1) spans = true;
    else if (key == "rowspan" && value >= 1 && value <= 256 && std::floor(value) == value) rowspan = static_cast<int>(value);
    else if (key == "cell_atom_em" && value > 0) em = value;
    else if (key == "cell_atom_lines" && value >= 1 && value <= 128 && std::floor(value) == value) lines = value;
    else return false;
    return true;
  }
};
// In fixed mode an explicit table width governs the columns, even when
// the cells overflow. An indefinite percentage behaves as an unbounded
// max-content request, not an unbounded minimum. Use the upper end of
// the float range that can still represent each integer CSS pixel.
inline void fixed_tracks(const cgpui::StyledElement& table, float& low, float& high) {
  const auto& size = table.style();
  if (const auto pct = size.percentage_size.width; pct && *pct > 0)
    high = std::ldexp(1.f, std::numeric_limits<float>::digits - 1);
  else if (size.preferred_size.width || table.flex_item().zeros.width)
    low = high = size.preferred_size.width;
  else if (!table.children().empty()) throw std::runtime_error("indefinite fixed table");
}

inline cgpui::Rect cell_absolute_box(const cgpui::Element& child, cgpui::Size size) {
  const auto flags = child.grid_placement().explicit_insets;
  const auto inset = child.inset();
  const auto* element = dynamic_cast<const cgpui::StyledElement*>(&child);
  if (!element || element->style().preferred_size.width || element->style().preferred_size.height ||
      !(flags.left && flags.top && flags.right && flags.bottom))
    throw std::runtime_error("unsupported cell containing block");
  return {{inset.left, inset.top}, {std::max(0.f, size.width - inset.left - inset.right),
                                  std::max(0.f, size.height - inset.top - inset.bottom)}};
}

} // namespace flex_wpt
