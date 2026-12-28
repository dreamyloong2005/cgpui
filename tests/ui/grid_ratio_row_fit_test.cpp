#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §§6.2, 12.1: use the fitted inline size for the row probe,
// even if a percentage block size can only resolve after row sizing.
void check(bool nested, bool vertical, int content, std::string track, std::string css,
           float row, float block, float in = 100) {
  const std::string mode = vertical ? "writing-mode:vertical-lr;" : "";
  const auto ratio = vertical ? "aspect-ratio:1/2;" : "aspect-ratio:2;";
  auto item = nested ? grid().grid_template(parse_grid_template(mode + "grid:" +
                            std::to_string(content) + "px / 100px").value()).child(div()).build()
                     : div().child(div().size(100, static_cast<float>(content))).build();
  item->set_grid_placement(parse_grid_placement(mode + ratio + "place-self:start;" + css).value());
  auto root = grid().grid_template(parse_grid_template(mode + "grid:" + track + " / 60px").value())
      .size(vertical ? 40 : 60, vertical ? 60 : 40).child(std::move(item)).build();
  const auto size = vertical ? Size{block, in} : Size{in, block};
  for (int pass = 0; pass < 2; ++pass) {
    const auto result = grid_test::grid_node(root).layout_grid({});
    if (result.rows.sizes.at(0) != row)
      throw std::runtime_error("unexpected row " + result.rows.resolved_css());
    grid_test::expect(root, 0, {{0, 0}, size});
  }
}
} // namespace

int main() {
  int failed = 0;
  for (bool nested : {false, true})
    for (bool vertical : {false, true}) {
      if (vertical && !nested) continue;
      const auto test = [&](int content, std::string track, std::string css, float row, float block,
                            float in = 100) {
        try { check(nested, vertical, content, track, css, row, block, in); }
        catch (const std::exception& e) {
          std::cerr << (vertical ? "vertical " : "horizontal ") << (nested ? "grid " : "block ")
                    << content << " " << track << " " << css << ": " << e.what() << '\n';
          ++failed;
        }
      };
      for (int content : {10, 70}) {
        test(content, "auto", "inline-size:100px;block-size:100%", 50, 50);
        test(content, "auto", "block-size:100%", 50, 50);
        test(content, "1fr", "block-size:100%", 50, 50);
        test(content, "min-content", "block-size:50%", 50, 25);
        test(content, "max-content", "block-size:calc(10px + 0%)", 50, 10);
        test(content, "40px", "block-size:50%", 40, 20);
        test(content, "auto", "block-size:100%;min-block-size:0", 40, 40);
        test(content, "auto", "block-size:100%;max-inline-size:30px", 40, 40, 30);
      }
      test(10, "auto", "block-size:auto", 50, 50);
      test(70, "auto", "block-size:auto", 70, 70);
    }
  return failed != 0;
}
