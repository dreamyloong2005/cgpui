#include "grid_test_support.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
using namespace cgpui;
using T = GridTrack;
using D = GridDistribution;

GridTemplate definition(int mode, bool rtl, int tracks, int dist) {
  const std::array flow{GridAutoFlow::row, GridAutoFlow::row_dense,
                        GridAutoFlow::column, GridAutoFlow::column_dense};
  const std::array align{D::start, D::center, D::end, D::space_evenly};
  const std::array<std::vector<T>, 4> columns{{
      {T::repeat(4, T::px(30))},
      {T::px(40), T::fr(), T::minmax(T::px(32), T::fr(2)), T::percent(10)},
      {T::repeat(4, T::minmax(T::px(10), T::fr()))},
      {T::px(30), T::px(20), T::px(25), T::px(35)},
  }};
  return {.columns = columns.at(tracks), .rows = {T::repeat(4, T::px(30))},
          .auto_columns = {T::px(16), T::px(22)}, .auto_rows = {T::px(12), T::px(18)},
          .flow = flow.at(mode), .column_gap = 6, .row_gap = 4,
          .justify_content = align.at(dist), .align_content = align.at(dist),
          .justify_items = GridAlign::normal, .align_items = GridAlign::normal,
          .rtl = rtl, .automatic_minimum = true};
}

int compare(std::istream& source, std::ostream& report, const std::string& writing) {
  int mode, tracks, dist, count = 0, failures = 0;
  float raw_max = 0, scaled_max = 0;
  int quantized = 0;
  bool rtl;
  const auto parsed = parse_grid_template("writing-mode:" + writing);
  if (!parsed) return 2;
  while (count < 512) {
    std::string name;
    if (!(source >> name >> mode >> rtl >> tracks >> dist) || name != writing) return 2;
    auto grid_style = definition(mode, rtl, tracks, dist);
    grid_style.writing_mode = parsed->writing_mode;
    auto root = grid().grid_template(grid_style).size(280, 220);
    std::array<Rect, 8> rects, raw;
    for (std::size_t i = 0; i < rects.size(); ++i) {
      auto& r = rects[i];
      auto& n = raw[i];
      int x, w, y, h, order;
      if (!(source >> x >> w >> y >> h >> order >> r.origin.x >> r.origin.y >>
            r.size.width >> r.size.height >> n.origin.x >> n.origin.y >>
            n.size.width >> n.size.height)) return 2;
      root = std::move(root).child(div().col_start(x).col_span(w)
          .row_start(y).row_span(h).grid_order(order));
    }
    const auto element = std::move(root).build();
    (void)element->layout({});
    for (std::size_t i = 0; i < rects.size(); ++i) {
      const auto got = grid_test::grid_node(element).children()[i]->layout_bounds().value();
      const auto error = [got](Rect r) {
        return std::max({std::abs(got.origin.x - r.origin.x),
            std::abs(got.origin.y - r.origin.y), std::abs(got.size.width - r.size.width),
            std::abs(got.size.height - r.size.height)});
      };
      scaled_max = std::max(scaled_max, error(rects[i]));
      raw_max = std::max(raw_max, error(raw[i]));
      if (error(raw[i]) > 0.04F) ++quantized;
      try {
        grid_test::expect(element, i, rects[i], 0.04F);
      } catch (const std::exception& e) {
        if (++failures <= 8) std::cerr << writing << " case " << count << ": " << e.what() << '\n';
      }
    }
    ++count;
  }
  report << writing << ": " << count << " grids; at 1x: " << quantized << " over 0.04px, max " << raw_max
         << "px; at 64x normalized: " << failures << " over 0.04px, max " << scaled_max
         << "px\n";
  return count == 512 && !failures ? 0 : 1;
}

} // namespace

int main() {
  if (const char* path = std::getenv("CGPUI_GRID_REFERENCE")) {
    std::ifstream source(path);
    if (!source) return 2;
    const auto result = std::filesystem::path(path).parent_path() / "report.txt";
    if (std::filesystem::exists(result)) return 2;
    std::ofstream report(result);
    int status = 0;
    for (const auto writing : {"horizontal-tb", "vertical-lr", "vertical-rl", "sideways-lr", "sideways-rl"})
      status = std::max(status, compare(source, report, writing));
    return (source >> std::ws).eof() ? status : 2;
  }
  // An ordinary test run needs neither an executable browser nor a fixture.
  auto root = grid().grid_template(definition(0, true, 0, 1)).size(280, 220)
      .child(div().col_span(2)).child(div().row_span(2)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{143, 44}, {66, 30}});
  grid_test::expect(root, 1, {{107, 44}, {30, 64}});
}
