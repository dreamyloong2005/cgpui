#include "grid_wpt_boxes.hpp"

#include <iostream>

namespace {
using namespace grid_wpt;

Request automatic() {
  Request r;
  r.kind = "reftest";
  r.context.profile = cgpui::GridCssProfile::lanes;
  r.css = "display:grid-lanes;fit-tolerance:0px;grid-template-columns:40px 70px";
  r.boxes = {
      {"", {{"lane_nested_columns", 1}, {"width", 110}}},
      {"grid-column:1/-1", {{"child_count", 2}, {"lane_inherited", 1}},
       "display:grid-lanes;fit-tolerance:0px;grid-template-columns:subgrid"},
      {"grid-column:1", {{"width", 10}, {"height", 10}}},
      {"grid-column:span 1", {{"child_count", 1}}, "display:grid;grid-template-columns:subgrid"},
      {"aspect-ratio:2", {{"min_width", 0}, {"min_height", 0}, {"fill_g", 128}, {"fill_r", 0}}}};
  return r;
}

void check(Request r, const std::string& expected) {
  const auto actual = layout(r, r.css);
  if (actual != expected) throw std::runtime_error("automatic subgrid paint: " + actual);
}

void edit() {
  Request r{"reftest", "lane-edit", "display:grid-lanes;grid-template-columns:40px 60px"};
  r.context.profile = cgpui::GridCssProfile::lanes;
  r.boxes = {{"", {{"width", 100}, {"move_child", 2}, {"before_child", 1}}},
             {"", {{"height", 20}, {"fill_r", 125}}},
             {"grid-column:span 2", {{"height", 20}, {"fill_r", 100}}},
             {"", {{"height", 20}, {"fill_r", 75}}}};
  r.to = "insert-before";
  check(r, "0 0 40 20 125 0 0 40 0 60 20 75 0 0 0 20 100 20 100 0 0");
  // Dense backfill requires a hole of the same used track breadth.
  r.css = "display:grid-lanes;grid-template-columns:50px 50px";
  r.to = "grid-lanes-pack:dense";
  check(r, "0 0 50 20 125 0 0 0 20 100 20 100 0 0 50 0 50 20 75 0 0");
}
} // namespace

int main() {
  try {
    edit();
    auto r = automatic();
    check(r, "40 0 70 35 0 128 0");
    // Redistribution without a change to the container's used width.
    r.property = "lane-track-update";
    r.to = "grid-template-columns:60px 50px";
    check(r, "60 0 50 25 0 128 0");
    r.to.clear();
    try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return 0; }
    throw std::runtime_error("missing template change accepted");
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
