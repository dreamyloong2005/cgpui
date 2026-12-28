#include "grid_wpt_boxes.hpp"

#include <iostream>

namespace {
using namespace grid_wpt;

void clipping() {
  Request r;
  r.kind = "reftest";
  r.property = "external-clip";
  r.boxes = {{"", {{"hidden", 1}, {"width", 76}, {"height", 32}, {"fill_r", 0}, {"fill_g", 128}}},
             {"", {{"child_count", 1}, {"left", -20}, {"stack_level_zero", 1}}, "display:grid"},
             {"aspect-ratio:auto 10 / 10", {{"image_canvas", 1}, {"image_width", 10},
                 {"image_height", 10}, {"height_percent", 200}, {"fill_r", 255}}}};
  const std::string green = "0 0 76 32 0 128 0";
  if (auto p = layout(r, r.css); p != green)
    throw std::runtime_error("expected clipped canvas: " + p);
  r.boxes[1].values["left"] = -19;
  if (auto p = layout(r, r.css); p != green + " 0 0 1 20 255 0 0")
    throw std::runtime_error("lost exposed canvas edge: " + p);
  r.boxes[2] = {"", {{"width", 200}, {"height_percent", 200}, {"fill_r", 255}}};
  if (auto p = layout(r, r.css); p != green)
    throw std::runtime_error("grandparent height leaked across Grid: " + p);
  r.boxes[2].values.erase("height_percent");
  r.boxes[2].values["height"] = 80;
  if (auto p = layout(r, r.css); p != green + " 0 0 76 32 255 0 0")
    throw std::runtime_error("expected full clipped fill: " + p);
}

void anonymous() {
  Request r;
  r.kind = "reftest";
  r.property = "external-split";
  r.css = "display:grid";
  r.boxes = {{"", {{"width", 320}}},
             {"A ", {{"text_em", 16}, {"paint_label", 1}, {"text_char_0", 65}}},
             {"", {{"absolute", 1}, {"viewport_cb", 1}}},
             {"B", {{"text_em", 16}, {"paint_label", 1}, {"text_char_0", 66}}}};
  const auto actual = layout(r, r.css);
  if (!actual.starts_with("G 41 1 ") || actual.find(" G 42 1 ") == std::string::npos)
    throw std::runtime_error("missing independent anonymous glyphs");
  r.property = "external-break";
  r.css.clear();
  r.boxes.erase(r.boxes.begin()+2);
  if (layout(r, r.css) != actual) throw std::runtime_error("did not split like a forced break");
}
} // namespace

int main() {
  try {
    clipping();
    anonymous();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
