#include "grid_wpt_boxes.hpp"

#include <iostream>

namespace {
using namespace grid_wpt;

void check(const Request& request, const std::string& expected) {
  auto actual = layout(request, request.css);
  if (actual != expected) throw std::runtime_error("unexpected placement frame: " + actual);
}

void rejects(const Request& request) {
  try { (void)layout(request, request.css); }
  catch (const std::runtime_error&) { return; }
  throw std::runtime_error("accepted invalid placement host");
}

void follow() {
  Request r{"reftest", "follow-first-item", "display:grid;grid-template-columns:100px 100px"};
  r.boxes = {{"", {{"width", 100}, {"padding_left", 20}, {"padding_right", 20}}},
             {"grid-row:1", {{"width", 30}, {"height", 5}}}, {"grid-row:2"}, {"grid-row:3"},
             {"grid-row:1", {{"stack_level_zero", 1}, {"fill_r", 50}, {"height", 5}}}, {"grid-row:2"}};
  check(r, "50 0 100 5 50 0 0");
  r.boxes[1].values["width"] = 41;
  check(r, "61 0 100 5 50 0 0");
  r.boxes[4].values.erase("stack_level_zero");
  rejects(r);
}

void reflow() {
  Request r{"reftest", "lane-width-update", "display:grid-lanes;grid-template-columns:auto;row-gap:3px"};
  r.context.profile = cgpui::GridCssProfile::lanes;
  r.boxes = {{"", {{"width", 500}}},
             {"", {{"min_content", 30}, {"max_content", 60}, {"line_height", 10},
                    {"word_0", 30}, {"word_1", 20}, {"space_width", 10}}},
             {"", {{"height", 10}, {"fill_r", 50}}}};
  r.to = "1%";
  check(r, "0 23 30 10 50 0 0");
  r.to = "100%";
  rejects(r);
}

void ratio() {
  Request r{"reftest", "lane-tolerance-ratio",
            "display:grid-lanes;grid-template-rows:50px 50px;fit-tolerance:10%"};
  r.context.profile = cgpui::GridCssProfile::lanes;
  r.boxes = {{"", {{"width", 100}, {"lane_intrinsic", 1}, {"lane_rows", 1}}},
             {"", {{"width", 25}}}, {"", {{"width", 10}}}, {"", {{"width", 10}, {"fill_r", 50}}}};
  r.to = "aspect-ratio:1/2";
  check(r, "25 0 10 50 50 0 0");
  r.to = "aspect-ratio:2/1";
  check(r, "10 50 10 50 50 0 0");
  r.boxes[1].values["width"] = 18; // minimum from both 50px tracks beats the preferred 50px
  check(r, "18 0 10 50 50 0 0");
  r.to = "aspect-ratio:auto";
  rejects(r);
}

void missing_image() {
  Request r{"reftest", "", "display:inline-grid-lanes;grid-template-columns:repeat(auto-fill,minmax(50px,100px))"};
  r.context.profile = cgpui::GridCssProfile::lanes;
  r.boxes = {{"", {{"max_width", 100}, {"lane_intrinsic", 1}}},
             {"aspect-ratio:auto 2 / 1", {{"width_percent", 100}, {"missing_image", 1}, {"fill_r", 50}}}};
  check(r, "0 0 100 50 50 0 0");
  r.boxes[1].css.clear();
  rejects(r);
}
} // namespace

int main() {
  try { follow(); reflow(); ratio(); missing_image(); }
  catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
