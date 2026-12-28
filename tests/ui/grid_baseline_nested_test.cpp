#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;

void content() {
  auto inner = parse_grid_template("grid:10px / 20px;align-content:baseline").value();
  auto g = grid().grid_template(parse_grid_template("grid:auto / 20px 20px;align-items:baseline").value())
      .child(grid().grid_template(inner).align_self(GridAlign::start).child(div().h(10)))
      .child(div().h(30)).build();
  const auto& nested = grid_test::grid_node(g).children()[0];
  auto& node = dynamic_cast<GridElement&>(*nested);
  for (const bool enabled : {true, false, true}) {
    inner.align_content = enabled ? GridDistribution::baseline : GridDistribution::normal;
    node.set_grid_template(inner);
    (void)g->layout({});
    const float shift = enabled ? 20.f : 0.f;
    expect(g, 0, {{0, 0}, {20, 10 + shift}});
    expect(nested, 0, {{0, shift}, {20, 10}});
    if (node.style_state().base.padding.top || node.grid_placement().content_baseline != GridContentBaseline::none)
      throw std::runtime_error("used content alignment persisted into the authored item");
  }
}

void fallback(std::string mode, std::string item, float x, bool absolute) {
  const auto outer = parse_grid_template("grid:100px / 100px").value();
  const auto inner = parse_grid_template("grid:10px / 20px;" + mode).value();
  auto child = grid().grid_template(inner).size(60, 40)
      .grid_placement(parse_grid_placement(item).value());
  if (absolute) child = std::move(child).absolute();
  auto g = grid().grid_template(outer).size(100, 100).child(std::move(child)).build();
  (void)g->layout({});
  expect(g, 0, {{x, 0}, {60, 40}});
}

// In a horizontal Grid column the RTL item uses vertical-rl for
// synthesis, so its first group shares the LTR item's last group.
void opposite_directions(std::string direction, bool rtl_last, bool ltr_last) {
  const auto t = parse_grid_template("grid:20px 20px / 100px;direction:" + direction).value();
  auto child = [](bool rtl, bool last) {
    auto spec = GridTemplate::css();
    spec.rtl = rtl;
    return grid().grid_template(spec).size(rtl ? 40 : 20, 20)
        .justify_self(last ? GridAlign::last_baseline : GridAlign::baseline);
  };
  auto g = grid().grid_template(t).child(child(true, rtl_last)).child(child(false, ltr_last)).build();
  (void)g->layout({});
  expect(g, 0, {{rtl_last ? 0.f : 60.f, 0}, {40, 20}});
  expect(g, 1, {{ltr_last ? (rtl_last ? 80.f : 60.f) : 0.f, 20}, {20, 20}});
}

void cyclic(bool fixed, bool explicit_fallback) {
  const std::string track = fixed ? "100px" : "auto";
  const auto own = parse_grid_placement(explicit_fallback ? "height:50%;align-self:safe self-end" : "height:50%");
  auto g = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 100px;align-items:last baseline").value()).h(100)
      .child(grid().grid_template(parse_grid_template("grid:auto / 100px").value())
          .grid_placement(own.value()).child(div().min_h(20))).build();
  (void)g->layout({});
  expect(g, 0, {{0, 50}, {100, 50}});
  const auto& nested = grid_test::grid_node(g).children()[0];
  // §11.4: fallback behaves as if originally specified, so the
  // intrinsic cycle cannot implicitly override normal distribution.
  const bool end = fixed && !explicit_fallback;
  expect(nested, 0, {{0, end ? 80.f : 50.f}, {100, end ? 20.f : 50.f}});
}

} // namespace

int main() {
  try {
    content();
    for (auto direction : {"ltr", "rtl"})
      for (bool a : {false, true})
        for (bool b : {false, true}) opposite_directions(direction, a, b);
    for (bool absolute : {false, true}) {
      cyclic(absolute, false);
      cyclic(absolute, true);
      fallback("direction:rtl", "justify-self:last baseline", 0, absolute);
      fallback("direction:rtl", "justify-self:self-start", 40, absolute);
      fallback("writing-mode:vertical-rl", "justify-self:baseline", 40, absolute);
      fallback("writing-mode:vertical-rl", "justify-self:self-end", 0, absolute);
      fallback("direction:rtl", "direction:ltr;justify-self:last baseline", 40, absolute);
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
