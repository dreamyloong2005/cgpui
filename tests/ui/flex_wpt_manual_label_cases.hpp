#pragma once

#include "flex_wpt_manual.hpp"

namespace flex_wpt::manual_checks {

// The two x's have the same font and integral origins. Their ink offsets
// within their respective border boxes must agree before and after reordering.
inline void margin_and_order() {
  const auto trace = manual_query(
      "2 2 order 6f726465723a30 2d31 -1 -1 - 2 2 width 220 height 72 "
      "- 6 0 width 64 height 32 text_em 16 text_char_0 120 margin_left 17 margin_top 11 "
      "6f726465723a30 4 0 width 64 height 32 text_em 16 text_char_0 120 "
      "-1 0 0 16777215 16777215 0 0 1 2");
  std::istringstream frames(trace);
  for (int expected : {-1, 0, 1, 2, 3}) {
    std::string line, css, tag, word, mask;
    std::getline(frames, line);
    std::istringstream in(line);
    int time, count;
    double progress;
    float root[4], item[2][4];
    in >> time >> progress >> css;
    for (auto& value : root) in >> value;
    for (auto& rect : item) for (auto& value : rect) in >> value;
    if (!(in >> tag >> count) || tag != "|" || time != expected || count != 4 ||
        item[0][0] != (time == 1 || time == 2 ? 81 : 17) || item[0][1] != 11)
      throw std::runtime_error("missing live manual order change");
    int seen = 0;
    float dx[2]{}, dy[2]{};
    while (count--) {
      int x, y, w, h, r, g, b, glyphs;
      if (!(in >> tag) || (tag != "R" && tag != "G") ||
          (tag == "G" && (!(in >> word >> glyphs) || word != "78" || glyphs != 1)) ||
          !(in >> x >> y >> w >> h >> r >> g >> b))
        throw std::runtime_error("unexpected manual paint");
      if (tag == "R") continue;
      if (!(in >> mask) || r != g || r != b || (r != 0 && r != 255))
        throw std::runtime_error("missing manual label color");
      const int i = r == 255 ? 0 : 1;
      dx[i] = x - item[i][0];
      dy[i] = y - item[i][1];
      seen |= 1 << i;
    }
    if (seen != 3 || dx[0] != dx[1] || dy[0] != dy[1])
      throw std::runtime_error("manual ink must not add flex margins a second time");
  }
}

} // namespace flex_wpt::manual_checks
