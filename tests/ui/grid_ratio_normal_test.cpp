#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §6.2: normal block-level sizing doesn't establish an explicit
// stretch. The first dimension below is always the logical inline size.
void check(bool vertical, bool nested, std::string css, float in, float block) {
  const std::string mode = vertical ? "writing-mode:vertical-lr;" : "";
  const auto p = parse_grid_placement(mode + (vertical ? "aspect-ratio:1/2;" : "aspect-ratio:2;") + css).value();
  auto child = nested ? grid().grid_template(parse_grid_template(mode + "grid:none").value())
                            .grid_placement(p).build()
                      : div().grid_placement(p).build();
  auto root = grid().grid_template(parse_grid_template(mode + "grid:40px / 60px").value())
      .child(std::move(child)).build();
  const auto size = vertical ? Size{block, in} : Size{in, block};
  for (int pass = 0; pass < 2; ++pass) {
    (void)root->layout({});
    grid_test::expect(root, 0, {{0, 0}, size});
  }
}

void content(bool nested) {
  auto child = nested ? grid().grid_template(parse_grid_template("grid:70px / 100px").value())
                            .child(div()).build()
                      : div().child(div().size(100, 70)).build();
  auto& item = *child;
  auto root = grid().grid_template(parse_grid_template("grid:40px / 60px").value())
      .child(std::move(child)).build();
  const auto test = [&](std::string css, Size size) {
    item.set_grid_placement(parse_grid_placement("aspect-ratio:2;" + css).value());
    (void)root->layout({});
    grid_test::expect(root, 0, {{0, 0}, size});
  };
  // Sizing §4.3: a ratio-dependent axis retains its own automatic
  // content minimum unless explicitly reset or scrollable.
  test("block-size:100%", {100, 40});
  test("block-size:100%;min-inline-size:0", {80, 40});
  test("block-size:100%;overflow:auto", {80, 40});
  test("max-block-size:20px", {40, 20});
  test("min-block-size:50px", {100, 50});
  test("max-block-size:20px;justify-self:stretch", {60, 20});
  test("block-size:40px", {100, 40});
}

} // namespace

int main() {
  int failed = 0;
  for (bool nested : {false, true}) {
    try { content(nested); }
    catch (const std::exception& e) {
      std::cerr << (nested ? "grid " : "block ") << e.what() << '\n';
      ++failed;
    }
  }
  for (bool vertical : {false, true})
    for (bool nested : {false, true}) {
      const auto test = [&](std::string css, float in, float block) {
        try { check(vertical, nested, css, in, block); }
        catch (const std::exception& e) {
          std::cerr << (vertical ? "vertical " : "horizontal ") << (nested ? "grid " : "block ")
                    << css << ": " << e.what() << '\n';
          ++failed;
        }
      };
      test("", 60, 30);
      test("max-block-size:20px", 40, 20);
      test("min-block-size:50px", 100, 50);
      test("max-block-size:50%", 40, 20);
      test("block-size:100%", 80, 40);
      test("block-size:50%", 40, 20);
      test("block-size:calc(50% + 5px)", 50, 25);
      test("block-size:100%;max-inline-size:50px", 50, 40);
      test("max-block-size:20px;min-inline-size:50px", 50, 20);
      test("min-block-size:50px;max-inline-size:70px", 70, 50);
      test("max-block-size:20px;inline-size:60px", 60, 20);
      test("max-block-size:20px;justify-self:stretch", 60, 20);
      test("block-size:100%;justify-self:stretch", 60, 40);
      test("block-size:100%;inline-size:100%", 60, 40);
      test("max-block-size:20px;padding:2px", 44, 24);
    }
  return failed != 0;
}
