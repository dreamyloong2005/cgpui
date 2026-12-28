#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;

class Line final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Line(float height, float line, std::string css = {})
      : StyledElement(Style{.preferred_size = {0, height}}), line_(line) {
    if (!css.empty()) set_grid_placement(parse_grid_placement(css).value());
  }
  float grid_min_content_width(DpiScale) const override { return 10; }
  std::optional<float> grid_baseline(Size, DpiScale, bool, bool width) const override {
    if (width) return {};
    return line_;
  }
 private:
  float line_;
};

void group(std::string track, float start) {
  auto g = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 10px 10px;align-items:last baseline").value())
      .child(std::make_unique<Line>(20, 4)).child(std::make_unique<Line>(20, 18)).build();
  for (int i = 0; i < 2; ++i) {
    const auto layout = grid_test::grid_node(g).layout_grid({});
    // The margin boxes fit individually in 25px, but together need 34px.
    expect(g, 0, {{0, start + 14}, {10, 20}});
    expect(g, 1, {{10, start}, {10, 20}});
    if (grid_test::grid_node(g).block_baseline(true) != start + 18 ||
        layout.scroll_size.height != start + 34)
      throw std::runtime_error("group displacement lost by exported baseline or overflow");
  }
}

void spans(float height, float delta) {
  auto g = grid().grid_template(parse_grid_template(
      "grid:25px 20px / 10px 10px;row-gap:5px;align-items:last baseline").value())
      .child(std::make_unique<Line>(height, height - 5, "grid-row:1/3"))
      .child(std::make_unique<Line>(18, 10, "grid-row:2")).build();
  (void)g->layout({});
  expect(g, 0, {{0, 47 - height + delta}, {10, height}});
  expect(g, 1, {{10, 32 + delta}, {10, 18}});
}

void projection() {
  auto g = grid().grid_template(parse_grid_template(
      "grid:30px / 10px 10px;align-items:last baseline").value())
      .child(grid().css_grid().subgrid_rows().pt(2).pb(3).align_items(GridAlign::last_baseline)
          .child(div().h(40)))
      .child(div().h(20)).build();
  (void)g->layout({});
  const auto& nested = grid_test::grid_node(g).children().front();
  expect(nested, 0, {{0, 2}, {10, 40}});
  expect(g, 1, {{10, 22}, {10, 20}});
}

void content(bool safe) {
  // Align §5.4: the overflowing safe edge no longer coordinates,
  // whereas unsafe end fixes the border and constrains the group.
  const auto css = std::string("align-content:last baseline;align-self:") +
                   (safe ? "safe end" : "unsafe end");
  auto g = grid().grid_template(parse_grid_template("grid:30px / 10px 10px").value())
      .child(std::make_unique<Line>(40, 4, css))
      .child(std::make_unique<Line>(20, 18, "align-self:last baseline")).build();
  (void)g->layout({});
  expect(g, 0, {{0, safe ? 0.f : -10.f}, {10, 40}});
  expect(g, 1, {{10, safe ? 10.f : -24.f}, {10, 20}});
}

void axes() {
  for (const std::string direction : {"ltr", "rtl"}) {
    auto g = grid().grid_template(parse_grid_template(
        "grid:10px 10px / 30px;justify-items:last baseline;direction:" + direction).value())
        .child(div().w(60)).child(div().w(20)).build();
    (void)g->layout({});
    const float x = direction == "ltr" ? 0.f : -30.f;
    expect(g, 0, {{x, 0}, {60, 10}});
    expect(g, 1, {{x, 10}, {20, 10}});
  }
}

void inline_fit() {
  struct Wide : StyledElement, GridIntrinsicMeasurement {
    Wide() : StyledElement(Style{}) {}
    float grid_min_content_width(DpiScale) const override { return 20; }
    LayoutOutput layout(LayoutInput in) const override {
      const auto size = constrain_size({200, 20}, in.constraints);
      set_layout_bounds({.size=size});
      return {.size=size};
    }
  };
  const auto h = parse_grid_placement("writing-mode:horizontal-tb").value();
  for (const std::string track : {"100px", "minmax(0,1fr)"}) {
    auto g = grid().grid_template(parse_grid_template(
        "grid:20px 20px / " + track + ";direction:rtl;justify-items:last baseline").value())
        .w(100).child(std::make_unique<Wide>()).child(div().w(20)).build();
    (void)g->layout({});
    expect(g, 0, {{0, 0}, {100, 20}});
    expect(g, 1, {{0, 20}, {20, 20}});
    auto wide = std::make_unique<Wide>();
    wide->set_grid_placement(h);
    auto v = grid().grid_template(parse_grid_template("writing-mode:vertical-lr;grid:" +
        track + " / 20px 20px;align-items:last baseline").value()).w(100)
        .child(std::move(wide)).child(div().w(20).grid_placement(h)).build();
    (void)v->layout({});
    expect(v, 0, {{0, 0}, {100, 20}});
    expect(v, 1, {{40, 20}, {20, 20}});
  }
}
} // namespace

int main() {
  try {
    group("25px", 0);
    group("auto", 0);
    group("50px", 16);
    spans(40, 0);
    spans(50, 3);
    projection();
    content(true);
    content(false);
    axes();
    inline_fit();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
