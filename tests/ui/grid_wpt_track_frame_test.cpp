#include "grid_wpt_boxes.hpp"

#include <iostream>

int main() {
  using namespace grid_wpt;
  Box text{"", {{"paint_label", 1}, {"monospace", 1}, {"text_em", 32}, {"line_height", 32},
                {"text_char_0", 'x'}}};
  const auto metrics = PaintLabel(text).measure("x").line_metrics;
  measure_paint_label(text);
  const AhemBox label(text, style_for(text));
  const auto size = label.layout({}).size;
  if (label.grid_baseline(size, {}, false, false) != 16 + (metrics.baseline - metrics.line_height / 2)) {
    std::cerr << "native label used a synthetic Ahem baseline\n";
    return 1;
  }
  for (bool lane : {false, true}) {
    Request r{"reftest", "track-frame"};
    r.context.profile = lane ? cgpui::GridCssProfile::lanes : cgpui::GridCssProfile::non_lanes;
    const std::string css = std::string(lane ? "display:grid-lanes;" : "display:grid;") +
                            "grid-template-columns:10px [end]";
    r.boxes = {{"", {{"width", 10}}},
               {"grid-column:1", {{"child_count", 1}}, "display:grid;grid-template-columns:subgrid [x] []"},
               {"", {{"height", 8}, {"fill_r", 1}, {"fill_g", 2}, {"fill_b", 3}}}};
    for (bool nested : {false, true}) {
      r.boxes[0].values["read_nested"] = nested;
      const auto tracks = nested ? "subgrid [x] []" : "10px [end]";
      auto got = layout(r, css);
      if (got != "10 8 8:" + encode(tracks) + ":0 0 10 8 1 2 3") {
        std::cerr << "unexpected native " << (lane ? "lane" : "grid") << " track frame: " << got << '\n';
        return 1;
      }
    }
    if (lane) {
      r.boxes[0].values["lane_tree"] = r.boxes[0].values["read_chain"] = 1;
      r.boxes.insert(r.boxes.begin()+2, Box{"grid-column:1", {{"child_count", 1}},
                                             "display:grid;grid-template-columns:subgrid [y]"});
      const auto measured = layout(r, css);
      if (measured != "10 8 8:" + encode("subgrid [x] []") + "/" + encode("subgrid [y] []") + ":0 0 10 8 1 2 3") {
        std::cerr << "missing nested line-name read: " << measured << '\n';
        return 1;
      }
    }
  }
}
