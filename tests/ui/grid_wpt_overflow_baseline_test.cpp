#include "grid_wpt_overflow_flex.hpp"

#include <iostream>

namespace {

// The independent inline-flex control must expose the actual flex
// item's baseline, not the unclipped glyph's raw font ascent.
void check(bool scroll, float inset, float border) {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.boxes = {{"", {{"cross_start", !scroll ? 1.F : 0.F},
                   {"border_top", border}, {"border_left", border}, {"border_bottom", border},
                   {"border_right", border}, {"stroke_r", 0}}},
             {"", {{"paint_label", 1}, {"text_em", 100}, {"text_char_0", 'X'}, {"ink_g", 80}}}};
  auto& b = r.boxes.back();
  if (scroll) for (auto key : {"clip_word", "scrollable_x", "scrollable_y", "hidden"}) b.values[key] = 1;
  const auto run = PaintLabel(b).measure("X");
  const float width = std::floor(run.logical_size.width * .8F);
  const float height = std::floor(run.line_metrics.baseline - inset);
  r.boxes[0].values["width"] = width;
  r.boxes[0].values["height"] = height;
  const auto expected = border + (scroll ? height : run.line_metrics.baseline);
  std::istringstream stream(overflow_flex(r, ""));
  float w, h, y;
  if (!(stream >> w >> h >> y) || w != width + 2*border || h != height + 2*border ||
      std::abs(y - expected) > .001F)
    throw std::runtime_error("inline flex reference: " + stream.str().substr(0, 30));
}
} // namespace

int main() {
  try {
    for (bool scroll : {false, true}) {
      check(scroll, 12, 3);
      check(scroll, 20, 4);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
