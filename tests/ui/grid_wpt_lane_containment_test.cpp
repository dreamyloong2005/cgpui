#include "grid_wpt_boxes.hpp"

#include <iostream>

namespace {
using namespace grid_wpt;

Request contained() {
  Request r;
  r.kind = "reftest";
  r.css = "display:grid-lanes";
  r.context.profile = cgpui::GridCssProfile::lanes;
  r.boxes = {{"", {{"lane_containment", 1}, {"inner_width", 90}, {"inner_height", 31},
                   {"fill_r", 1}, {"fill_g", 2}, {"fill_b", 3}}}};
  return r;
}

void expect(const Request& r, const std::string& expected) {
  const auto actual = layout(r, r.css);
  if (actual != expected) throw std::runtime_error("size containment paint: " + actual);
}

void specified_sizes() {
  auto r = contained();
  expect(r, "0 0 90 31 1 2 3");
  r.boxes[0].values["width"] = 451;
  expect(r, "0 0 451 31 1 2 3");
  r.boxes[0].values["height"] = 50;
  expect(r, "0 0 451 50 1 2 3");
  r.boxes[0].values.erase("width");
  expect(r, "0 0 90 50 1 2 3");
  r.boxes[0].values.erase("inner_height");
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("missing intrinsic height accepted");
}

void frames() {
  auto r = contained();
  auto& child = r.boxes[0].values;
  child.erase("lane_containment");
  child.insert({{"border_left", 7}, {"border_right", 3}, {"border_bottom", 5},
                {"border_top", 2}, {"stroke_r", 0}});
  r.boxes.insert(r.boxes.begin(), Box{"", {{"lane_containment", 1}, {"max_content_frame", 1},
      {"border_top", 1}, {"border_bottom", 1}, {"border_left", 1}, {"border_right", 1},
      {"stroke_r", 0}, {"stroke_b", 255}}});
  expect(r, "0 0 102 1 0 0 255 101 1 1 38 0 0 255 0 39 102 1 0 0 255 0 1 1 38 0 0 255 "
            "1 1 100 38 1 2 3 1 1 100 2 0 0 0 98 3 3 31 0 0 0 1 34 100 5 0 0 0 1 3 7 31 0 0 0");
}

void overflow() {
  auto r = contained();
  r.boxes.front().values["width"] = 300;
  r.boxes.front().values["inner_height"] = 3;
  r.boxes.push_back({"", {{"paint_label", 1}, {"text_char_0", 88}, {"text_em", 20}}});
  const auto actual = layout(r, r.css);
  if (!actual.starts_with("0 0 300 3 1 2 3 G 58 1 "))
    throw std::runtime_error("size containment clipped overflowing text: " + actual);
}

void changed_size() {
  auto r = contained();
  r.boxes.front().values.erase("lane_containment");
  r.boxes.front().values.insert({{"updated_width", 7}, {"updated_height", 12}});
  r.boxes.insert(r.boxes.begin(), Box{"", {{"lane_containment", 1}, {"max_content_frame", 1}}});
  expect(r, "0 0 7 12 1 2 3");
  r.boxes[1].values.erase("updated_height");
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("incomplete update accepted");
}

void bitmap() {
  auto r = contained();
  const std::string digest(64, '1');
  r.boxes = {{digest, {{"bitmap_width", 320}, {"bitmap_height", 240},
                       {"inner_width", 61}, {"inner_height", 110}}}};
  r.property = "lane-bitmap";
  expect(r, digest + " 0 0 61 110");
  r.boxes[0].values["inner_width"] = 62;
  expect(r, digest + " 0 0 62 110");
  r.css.clear();
  r.property = "bitmap-reference";
  r.boxes[0].values = {{"bitmap_width", 320}, {"bitmap_height", 240}, {"width", 61}, {"height", 110}};
  expect(r, digest + " 0 0 61 110");
  r.boxes[0].css.pop_back();
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("invalid asset identity accepted");
}

void panels() {
  auto r = contained();
  r.property = "contained-panel";
  r.css += ";contain:size;grid-template-rows:40px 50px;gap:5px;inline-size:max-content";
  r.boxes[0].values["lane_rows"] = 1;
  r.boxes.push_back({"", {{"fill_r", 1}, {"width", 12}, {"height", 10}, {"opacity", 0.5F}}});
  r.boxes.push_back(r.boxes.back());
  const auto first = layout(r, r.css);
  if (!first.starts_with("90 31 | 0 0 90 31 1 2 3 1 0 ") ||
      !first.contains(" | 0 45 12 10 1 0 0 0.5 0 "))
    throw std::runtime_error("missing translucent overflow: " + first);
  r.context.profile = cgpui::GridCssProfile::non_lanes;
  r.css = "display:grid;contain:size;grid-template:40px 50px / 12px;gap:5px;inline-size:max-content";
  expect(r, first);
  r.boxes.resize(1);
  r.boxes[0].values["inner_height"] = 0;
  expect(r, "90 0");
}

void writing_frame() {
  auto r = contained();
  r.property = "lane-frame";
  r.css += ";writing-mode:vertical-rl";
  r.boxes = {{"", {{"lane_writing", 1}, {"border_left", 1}, {"stroke_r", 10}}},
             {"", {{"inner_width", 84}, {"inner_height", 50}, {"padding_right", 9}, {"fill_r", 20}}},
             {"", {{"paint_label", 1}, {"text_char_0", 88}, {"text_em", 16},
                   {"vertical", 1}, {"vertical_rl", 1}}}};
  auto ref = r;
  ref.css.clear();
  ref.boxes.front().values["fixed_reference"] = 1;
  ref.boxes[1].values = {{"width", 84}, {"height", 50}, {"padding_right", 9}, {"fill_r", 20}};
  const auto actual = layout(r, r.css);
  if (!actual.starts_with("94 50 : ") || actual.find(" G 58 1 ") == std::string::npos ||
      actual != layout(ref, ref.css)) throw std::runtime_error("incorrect contained vertical text frame");
  r.css = "display:grid-lanes;writing-mode:vertical-lr";
  r.boxes[2].values["vertical_rl"] = 0;
  if (layout(r, r.css) == actual) throw std::runtime_error("lost vertical line direction");
}
} // namespace

int main() {
  try {
    specified_sizes();
    frames();
    overflow();
    changed_size();
    bitmap();
    panels();
    writing_frame();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
