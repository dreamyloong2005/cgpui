#pragma once

#include "cgpui/ui/element_text_nodes.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt {

// Shape both possible plain-text line arrangements, independently of
// the flex children, mutation or reference choice. A plain label supplies
// its own unforced advance and height, not the measured flex item size.
inline void run_probes(std::ostream& out, const std::string& first, const std::string& last) {
  using namespace cgpui;
  const auto style = Style{}.with_font_size(16).with_foreground_color(rgb(0, 0, 0));
  const auto plain = [](const std::string& text) {
    std::istringstream input(text);
    std::string line, word;
    while (input >> word) {
      if (!line.empty()) line += ' ';
      line += word;
    }
    return line;
  };
  for (bool split : {false, true}) {
    PaintList list;
    float y = 0;
    const auto add = [&](const std::string& raw) {
      LabelElement label(plain(raw), style);
      const auto size = label.layout({}).size;
      label.place_layout({{0, y}, size});
      label.paint(list);
      y += size.height;
    };
    if (split) {
      add(first);
      add(last);
    } else add(first + last);
    out << '|';
    visual_detail::stream(out, list);
  }
}

} // namespace flex_wpt
