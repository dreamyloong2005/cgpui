#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §12.1, Sizing §5.2.1: during column measurement a cyclic
// preferred size behaves as auto. After sizing it resolves normally.
void check(bool vertical, bool nested, std::string track, std::string css, float column, float in) {
  const std::string mode = vertical ? "writing-mode:vertical-lr;" : "";
  auto child = nested ? grid().grid_template(parse_grid_template(mode + "grid:70px / 100px").value())
                            .child(div()).build()
                      : div().child(vertical ? div().size(70, 100) : div().size(100, 70)).build();
  const auto ratio = vertical ? "aspect-ratio:1/2;" : "aspect-ratio:2;";
  child->set_grid_placement(parse_grid_placement(mode + ratio + "align-self:stretch;" + css).value());
  auto root = grid().grid_template(parse_grid_template(mode + "grid:40px / " + track).value())
      .size(vertical ? 40 : 60, vertical ? 60 : 40).child(std::move(child)).build();
  const auto size = vertical ? Size{40, in} : Size{in, 40};
  for (int pass = 0; pass < 2; ++pass) {
    const auto result = grid_test::grid_node(root).layout_grid({});
    if (result.columns.sizes.at(0) != column || result.rows.sizes.at(0) != 40)
      throw std::runtime_error("unexpected tracks " + result.rows.resolved_css() +
                               " / " + result.columns.resolved_css());
    grid_test::expect(root, 0, {{0, 0}, size});
  }
}
} // namespace

int main() {
  int failed = 0;
  for (bool vertical : {false, true})
    for (bool nested : {false, true}) {
      const auto test = [&](std::string track, std::string css, float column, float in) {
        try { check(vertical, nested, track, css, column, in); }
        catch (const std::exception& e) {
          std::cerr << (vertical ? "vertical " : "horizontal ") << (nested ? "grid " : "block ")
                    << track << " " << css << ": " << e.what() << '\n';
          ++failed;
        }
      };
      test("auto", "inline-size:auto", 100, 100);
      test("auto", "inline-size:100%", 100, 100);
      test("auto", "inline-size:50%", 100, 50);
      test("auto", "inline-size:calc(10px + 0%)", 100, 10);
      test("auto", "inline-size:50%;block-size:40px", 100, 50);
      test("min-content", "inline-size:50%", 100, 50);
      test("1fr", "inline-size:50%", 100, 50);
      test("60px", "inline-size:50%", 60, 30);
      test("auto", "inline-size:50%;min-inline-size:0", 60, 30);
      test("auto", "inline-size:50%;overflow:hidden", 60, 30);
      test("auto", "inline-size:50%;max-inline-size:75px", 75, 37.5F);
    }
  return failed != 0;
}
