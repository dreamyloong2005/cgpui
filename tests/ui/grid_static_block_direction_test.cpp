#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §10.1 selects the percentage basis. For auto insets Position
// §3.5.2 instead takes direction from the static-position parent.
void placed(bool rtl, const char* css, Point wanted, std::optional<bool> item = {},
            std::optional<bool> inner = {}, bool relative = false) {
  auto tracks = parse_grid_template("grid:20px 40px / 30px 50px").value();
  tracks.rtl = rtl;
  const auto p = parse_grid_placement(std::string("grid-area:1/1/2/2;") + css).value();
  auto abs = div().absolute().grid_placement(p).w_pct(50).h_pct(50).build();
  const auto& leaf = *abs;
  auto wrapper = div().grid_placement({.rtl = inner}).w(44)
      .child(div().size(6, 7)).child(std::move(abs)).build();
  const auto& block = *wrapper;
  auto host = relative ? div().relative() : div();
  auto grid = div().grid_template(tracks).p(5)
      .child(std::move(host).grid_placement({.rtl = item}).row_start(2).col_start(2)
          .p(3).child(std::move(wrapper))).build();
  (void)grid->layout({});
  grid_test::expect(grid, 0, {{rtl ? 5.f : 35.f, 25}, {50, 40}});
  const auto frame = block.layout_bounds().value();
  if (frame.size.width != 44 || frame.origin.x != (rtl ? 8.f : 38.f))
    throw std::runtime_error("static wrapper expected 44px, got " + std::to_string(frame.size.width) +
        " at " + std::to_string(frame.origin.x));
  const auto r = leaf.layout_bounds().value();
  const Size size = relative ? Size{25, 20} : Size{15, 10};
  if (r.origin.x != wanted.x || r.origin.y != wanted.y ||
      r.size.width != size.width || r.size.height != size.height)
    throw std::runtime_error(std::string(css) + ": expected " + std::to_string(wanted.x) +
        ", " + std::to_string(wanted.y) + "; got " + std::to_string(r.origin.x) +
        ", " + std::to_string(r.origin.y) + " " + std::to_string(r.size.width) +
        "x" + std::to_string(r.size.height));
}
} // namespace

int main() {
  try {
    // In RTL column 2 occupies [5,55], column 1 [55,85].
    // The static-position rectangle spans [8,52] at y=35.
    placed(true, "", {37, 35});
    placed(true, "place-self:center", {22.5F, 30});
    placed(true, "place-self:end", {8, 25});
    placed(true, "direction:ltr;justify-self:self-start", {8, 35});
    placed(true, "left:2px", {57, 35});
    placed(true, "right:2px", {68, 35});
    placed(true, "bottom:2px", {37, 13});
    placed(true, "", {8, 35}, false);
    placed(true, "", {37, 35}, false, true);
    placed(false, "", {67, 35}, true);
    placed(false, "", {38, 35}, true, false);
    // For two definite insets, start uses the absolute CB direction;
    // self-start uses the child's direction inherited via both wrappers.
    placed(true, "left:0;right:0;justify-self:start", {70, 35}, false);
    placed(true, "left:0;right:0;justify-self:self-start", {55, 35}, false);
    placed(false, "left:0;right:0;justify-self:self-start", {20, 35}, true);
    placed(false, "left:0;right:0;justify-self:start", {60, 35}, true, false, true);
    placed(true, "left:0;right:0;justify-self:start", {5, 35}, false, true, true);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
