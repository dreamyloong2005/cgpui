#include "grid_wpt_boxes.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace grid_wpt;

void expect(const Request& r, const std::string& commands) {
  const auto actual = layout(r, r.css);
  if (actual != commands) throw std::runtime_error("unexpected positioned paint: " + actual);
}

Request pair() {
  Request r;
  r.kind = "reftest";
  r.css = "display:grid;grid-template-columns:40px 60px;grid-template-rows:30px";
  r.boxes = {{"", {{"width", 100}}},
             {"grid-column:2;grid-row:1", {{"item_position_host", 1}, {"child_count", 2},
                                            {"stack_level_zero", 1}}},
             {"", {{"fixed", 1}, {"viewport_cb", 1}, {"width", 90}, {"height", 70}, {"fill_r", 255}}},
             {"", {{"absolute", 1}, {"width_percent", 50}, {"height_percent", 100}, {"fill_r", 255}}}};
  return r;
}

void containing_blocks() {
  auto r = pair();
  expect(r, "40 0 90 70 255 0 0 40 0 30 30 255 0 0");
  r.boxes[2].values = {{"fixed", 1}, {"viewport_cb", 1}, {"width_percent", 25},
                       {"height_percent", 25}, {"fill_r", 5}};
  expect(r, "40 0 200 150 5 0 0 40 0 30 30 255 0 0");
  r.boxes[1].values["child_count"] = 1;
  const auto leaf = r.boxes.back();
  r.boxes[2].values = {{"item_position_host", 1}, {"child_count", 1}, {"static_wrapper", 1}};
  r.boxes[3] = r.boxes[2];
  r.boxes[3].values["inline_wrapper"] = 1;
  r.boxes.push_back(leaf);
  expect(r, "40 0 30 30 255 0 0");
  r.boxes.back() = pair().boxes[2];
  expect(r, "40 0 90 70 255 0 0");
  r.boxes.back().values.erase("viewport_cb");
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("fixed positioning silently used the Grid item");
}

void stacking() {
  auto r = pair();
  r.css = "display:grid;grid-template-columns:100px;grid-template-rows:100px";
  r.boxes[1].css = "grid-column:1;grid-row:1";
  r.boxes[2].values["width"] = r.boxes[2].values["height"] = 100;
  r.boxes[3].values["width_percent"] = 100;
  r.boxes.push_back({r.boxes[1].css, {{"absolute", 1}, {"viewport_cb", 1}, {"width", 100},
                                       {"height", 100}, {"fill_r", 0}, {"fill_g", 128}}});
  expect(r, "0 0 100 100 255 0 0 0 0 100 100 255 0 0 0 0 100 100 0 128 0");
  std::rotate(r.boxes.begin()+1, r.boxes.end()-1, r.boxes.end());
  expect(r, "0 0 100 100 0 128 0 0 0 100 100 255 0 0 0 0 100 100 255 0 0");
}
} // namespace

int main() {
  try {
    containing_blocks();
    stacking();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
