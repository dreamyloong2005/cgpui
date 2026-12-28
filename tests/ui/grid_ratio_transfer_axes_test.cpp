#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(bool nested, const std::string& tracks, const std::string& css, Size area, Size item) {
  auto child = nested ? grid().grid_template(parse_grid_template("grid:70px / 100px").value())
                            .child(div()).build()
                      : div().child(div().size(100, 70)).build();
  child->set_grid_placement(parse_grid_placement("place-self:normal;aspect-ratio:2;" + css).value());
  auto root = grid().grid_template(parse_grid_template("grid:" + tracks).value())
      .size(60, 40).child(std::move(child)).build();
  for (int pass = 0; pass < 2; ++pass) {
    const auto result = grid_test::grid_node(root).layout_grid({});
    if (result.columns.sizes.at(0) != area.width || result.rows.sizes.at(0) != area.height)
      throw std::runtime_error("unexpected tracks " + result.rows.resolved_css() +
                               " / " + result.columns.resolved_css());
    grid_test::expect(root, 0, {{0, 0}, item});
  }
}
} // namespace

int main() {
  int failed = 0;
  for (bool nested : {false, true}) {
    const auto test = [&](std::string tracks, std::string css, Size area, Size item) {
      try { check(nested, tracks, css, area, item); }
      catch (const std::exception& e) {
        std::cerr << (nested ? "grid " : "block ") << tracks << " " << css << ": " << e.what() << '\n';
        ++failed;
      }
    };
    for (bool percentage : {false, true}) {
      const std::string width = percentage ? "width:100%;" : "width:auto;";
      for (std::string column : {"auto", "1fr"}) {
        // Grid §6.6: max-height caps the content size suggestion at 40px.
        // A cyclic width resolves only after the column grows to 60px.
        for (std::string row : {"auto", "40px", "minmax(auto,40px)", "1fr"})
          test(row + " / " + column, width + "max-height:20px", {60, 40}, {percentage ? 60.F : 40.F, 20});

        // Grid §§6.2, 12.1 and Sizing 4 §§4.3–4: the automatic content
        // floor on the block axis isn't a definite minimum to transfer
        // back into the column. An explicit minimum of the same size is.
        for (std::string row : {"auto", "1fr"}) {
          test(row + " / " + column, width, {100, 70}, {100, 70});
          test(row + " / " + column, width + "min-height:70px", {140, 70}, {140, 70});
        }
      }
      // A fixed track maximum caps the automatic minimum, not the
      // intrinsic content or the height of the ratio-bearing item.
      test("auto / minmax(auto,60px)", width, {60, 70}, {60, 70});
      test("minmax(auto,40px) / auto", width, {100, 40}, {100, 70});
    }
  }
  return failed != 0;
}
