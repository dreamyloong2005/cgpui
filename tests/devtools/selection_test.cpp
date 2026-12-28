#include "cgpui/devtools/selection.hpp"

int main() {
  using namespace cgpui;
  using namespace cgpui::devtools;
  FrameSample frame{.key = {7, {2}, 3, 4}, .viewport = {100, 80}};
  frame.nodes = {
      {.key = "root", .bounds = Rect{{}, frame.viewport}},
      {.parent = 0, .key = "demo/bar", .bounds = Rect{{10, 20}, {100, 60}}},
      {.parent = 1, .bounds = Rect{{20, 20}, {50, 30}}},
      {.parent = 0, .key = "demo/slider", .bounds = Rect{{20, 20}, {30, 30}}}};
  const auto hits = bounds_candidates(frame, {25, 25});
  if (hits.size() != 4 || hits[0].index != 3 || hits[1].index != 2 ||
      hits[3].index != 0 || !bounds_candidates(frame, {102, 21}).empty()) return 1;
  if (parent(frame, hits[3]) || parent(frame, hits[1]) != std::optional{hits[2]}) return 2;
  if (display_path(frame, 2) != "root > demo/bar" || search_keys(frame, "demo/").size() != 2 ||
      search_keys(frame, "root > demo/bar") != std::vector{hits[2]} ||
      !search_keys(frame, "absent").empty() || search_keys(frame, "").size() != 4) return 3;
  frame.key.present_sequence++;
  if (parent(frame, hits[1]) || parent(frame, {frame.key, 55})) return 4;
  frame.nodes[1].parent = 2;
  return parent(frame, {frame.key, 1}) ? 5 : 0;
}
