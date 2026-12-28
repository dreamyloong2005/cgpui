#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;
using T = GridTrack;

void constraints() {
  auto g = grid().grid_cols({T::minmax(T::px(80), T::fr()), T::fr(2),
                              T::percent(25)}).grid_rows(1).size(240, 15)
      .column_gap(5).child(div()).child(div()).child(div()).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {80, 15}});
  expect(g, 1, {{85, 0}, {90, 15}});
  expect(g, 2, {{180, 0}, {60, 15}});

  auto f = grid().grid_cols({T::minmax(T::px(10), T::px(35)), T::fr(0.5F)})
      .size(135, 20).child(div()).child(div()).build();
  (void)f->layout({});
  expect(f, 0, {{0, 0}, {35, 20}});
  expect(f, 1, {{35, 0}, {50, 20}});
}

void repeat_groups() {
  auto g = grid().grid_template({
      .columns = {T::px(10), T::fr()},
      .column_repeats = {{.before = 1, .tracks = {T::px(30), T::px(10)},
                          .names = {{"left"}, {"right"}, {}},
                          .mode = T::Repeat::fill}}})
      .size(145, 12).child(div().col_start("left", 2).col_end("right", 3))
      .child(div().col_start(-2).row_start(1)).build();
  (void)g->layout({});
  expect(g, 0, {{50, 0}, {70, 12}});
  expect(g, 1, {{130, 0}, {15, 12}});
}

void auto_repeat() {
  for (bool collapse : {false, true}) {
    const auto item = T::minmax(T::px(40), T::fr());
    auto g = grid().grid_cols({collapse ? T::auto_fit(item) : T::auto_fill(item)})
        .column_gap(10).w_pct(100).h(20)
        .child(div()).child(div()).build();
    (void)g->layout({.constraints = {.max_size = {190, 80}}});
    const float w = collapse ? 90.0F : 40.0F;
    expect(g, 1, {{w + 10, 0}, {w, 20}});
    (void)g->layout({.constraints = {.max_size = {95, 80}}});
    expect(g, 1, {{52.5F, 0}, {42.5F, 20}});
  }
}

void intrinsic_tracks() {
  auto g = grid().grid_cols({T::min_content(), T::max_content(), T::fit_content(90)})
      .child(label("red red red red red red").build())
      .child(label("red red red red red red").build())
      .child(label("red red red red red red").build()).build();
  (void)g->layout({});
  const auto& items = grid_test::grid_node(g).children();
  const auto a = items[0]->layout_bounds()->size;
  const auto b = items[1]->layout_bounds()->size;
  const auto c = items[2]->layout_bounds()->size;
  if (!(a.width > 0 && a.width < c.width && c.width == 90 && b.width > 90)) {
    throw std::runtime_error("intrinsic text widths");
  }
}

void spanning_limits() {
  auto bounded = div().css_grid().grid_cols({T::minmax(T::auto_size(), T::px(20)),
                                            T::auto_size()})
      .grid_rows({T::px(10), T::px(10)}).w(100)
      .child(div().col_span(2).w(100))
      .child(div()).child(div()).build();
  (void)bounded->layout({});
  expect(bounded, 1, {{0, 10}, {20, 10}});
  expect(bounded, 2, {{20, 10}, {80, 10}});

  // §12.5.1: exhaust a non-affected track's spare capacity before
  // exceeding the affected track's growth limit.
  auto spare = div().css_grid().w(80)
      .grid_cols({T::minmax(T::auto_size(), T::px(20)), T::minmax(T::px(0), T::px(100))})
      .grid_rows({T::px(10), T::px(10)})
      .child(div().col_span(2).w(100)).child(div()).child(div()).build();
  (void)spare->layout({});
  expect(spare, 1, {{0, 10}, {20, 10}});
  expect(spare, 2, {{20, 10}, {80, 10}});

  // §12.5: only the empty second track still has infinite growth potential.
  // An out-of-flow marker reads its offset without contributing to sizing.
  auto empty = div().css_grid().grid_cols({T::auto_size(), T::auto_size()})
      .w(100).child(div().size(10, 8)).child(div().col_span(2).size(100, 8))
      .child(div().absolute().col_start(2).size(1, 1)).build();
  (void)empty->layout({});
  expect(empty, 2, {{10, 0}, {1, 1}});

  auto text = label("red red red red red red red").build();
  text->set_grid_placement({.column = {.span = 2}});
  auto fitted = div().css_grid().grid_cols({T::fit_content(40), T::fit_content(40)})
      .child(std::move(text)).build();
  if (fitted->layout({}).size.width != 80)
    throw std::runtime_error("fit-content spanning cap");

  // Equal-span siblings must plan increases against the same initial bases.
  for (bool reverse : {false, true}) {
    auto g = div().css_grid().grid_cols({T::repeat(3, T::auto_size())})
        .grid_rows({T::px(10), T::px(10)})
        .child(div().row_start(1).col_start(reverse ? 2 : 1).col_span(2).w(reverse ? 140 : 100))
        .child(div().row_start(1).col_start(reverse ? 1 : 2).col_span(2).w(reverse ? 100 : 140))
        .child(div().row_start(2).col_start(1)).child(div().row_start(2).col_start(2))
        .child(div().row_start(2).col_start(3)).build();
    (void)g->layout({});
    expect(g, 2, {{0, 10}, {50, 10}});
    expect(g, 3, {{50, 10}, {70, 10}});
    expect(g, 4, {{120, 10}, {70, 10}});
  }
}

void intrinsic_spans() {
  struct Run final : StyledElement, GridIntrinsicMeasurement {
    Run(float min, float max, Style s = {}) : StyledElement(s), longest(min), total(max) {}
    float grid_min_content_width(DpiScale) const override { return longest; }
    LayoutOutput layout(LayoutInput in) const override {
      const float h = in.constraints.max_size.width < total ? 20.0F : 10.0F;
      const Size size = constrain_size({total, h}, in.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
    float longest, total;
  };
  auto constrained = div().css_grid().w(10)
      .grid_cols({T::minmax(T::min_content(), T::auto_size())})
      .child(std::make_unique<Run>(10, 60, Style{}.with_min_size({40, 0})))
      .child(div()).build();
  (void)constrained->layout({});
  expect(constrained, 1, {{0, 20}, {40, 0}});
  // §12.5.1: the extra 5px after the second track reaches its limit
  // go to the first track (not affected in the max-content phase).
  auto words = std::make_unique<Run>(50, 170);
  words->set_grid_placement({.column = {.span = 2}});
  auto bounded = div().css_grid().w(1000)
      .grid_cols({T::minmax(T::min_content(), T::px(50)),
                  T::minmax(T::max_content(), T::px(140))})
      .child(std::move(words)).child(div()).child(div()).build();
  (void)bounded->layout({});
  expect(bounded, 0, {{0, 0}, {190, 10}});
  expect(bounded, 2, {{50, 10}, {140, 0}});

  // Rounding each track or line independently must not turn a run
  // that fits exactly into two lines.
  for (int n : {7, 13, 27, 46, 79}) {
    auto line = std::make_unique<Run>(60, 120);
    line->set_grid_placement({.column = {.span = n}});
    auto narrow = div().css_grid().w(1000).grid_cols({T::repeat(n, T::auto_size())})
        .justify_content(GridDistribution::start).child(std::move(line)).build();
    (void)narrow->layout({});
    expect(narrow, 0, {{0, 0}, {120, 10}});
  }
}

void max_content_minimum() {
  auto p = parse_grid_placement("min-height:max-content;grid-row:1");
  if (!p || serialize_grid_css(*p).find("min-height: max-content;") == std::string::npos)
    throw std::runtime_error("max-content item minimum not preserved");
  struct Wrap final : StyledElement {
    Wrap() : StyledElement(Style{}.with_preferred_size({0, 1})) {}
    LayoutOutput layout(LayoutInput input) const override {
      // A specified height must not mask the intrinsic block size.
      const float h = input.constraints.max_size.width < 50 ? 20.0F : 10.0F;
      auto size = constrain_size({50, style().preferred_size.height ? style().preferred_size.height : h},
                                 input.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
  };
  auto item = std::make_unique<Wrap>();
  item->set_grid_placement(*p);
  auto g = div().css_grid().w_pct(100).h(1).grid_cols({T::minmax(T::px(0), T::fr())})
      .grid_rows({T::minmax(T::auto_size(), T::px(2)), T::px(1)})
      .child(std::move(item)).child(div().row_start(2)).build();
  for (float width : {30.0F, 60.0F, 30.0F}) {
    (void)g->layout({.constraints = {.max_size = {width, 30}}});
    const float h = width < 50 ? 20.0F : 10.0F;
    expect(g, 0, {{0, 0}, {width, h}});
    expect(g, 1, {{0, h}, {width, 1}});
  }
  auto q = parse_grid_placement("min-width:max-content;min-height:max-content");
  if (!q) throw std::runtime_error("intrinsic minimum syntax");
  auto fixed = div().css_grid().grid_rows({T::px(4)}).grid_cols({T::px(3)})
      .child(div().grid_placement(*q).size(1, 1).p(2).child(div().size(30, 20))).build();
  (void)fixed->layout({});
  expect(fixed, 0, {{0, 0}, {34, 24}});
}

void automatic_minimum_insets() {
  // §6.6 clamps the content box, not the margin box. A second item
  // reveals the track size independently of the decorated item's box.
  const auto bounded = T::minmax(T::auto_size(), T::px(0));
  for (int n : {1, 2}) {
    auto grid = div().css_grid().w(50).grid_cols({T::repeat(n, bounded)})
        .grid_rows({T::px(20), T::px(20)})
        .child(div().col_span(n).p(3).m(2).child(div().w(100)))
        .child(div().col_span(n)).build();
    (void)grid->layout({});
    expect(grid, 0, {{0, 0}, {10, 20}});
    expect(grid, 1, {{0, 20}, {10, 20}});
  }
  // A fixed zero track does not grow. The insets must still fit even
  // though the item's outer box now overflows its allocated area.
  auto fixed = div().css_grid().grid_cols({T::px(20)}).grid_rows({T::px(0)})
      .child(div().p(3).m(2)).build();
  (void)fixed->layout({});
  expect(fixed, 0, {{0, 0}, {20, 10}});
}

void axis_scrollability() {
  // Scrollable overflow affects the automatic minimum only on that axis.
  // With no free space, the other axis must still grow for its content.
  for (bool x : {false, true}) {
    GridPlacement style{.scrollable_x = x, .scrollable_y = !x};
    auto g = div().css_grid().size(1, 1)
        .grid_cols({T::auto_size()}).grid_rows({T::auto_size()})
        .child(div().grid_placement(style).child(div().size(100, 50))).build();
    (void)g->layout({});
    expect(g, 0, {{0, 0}, {x ? 1.0F : 100.0F, x ? 50.0F : 1.0F}});
  }
}

void non_stretched_content() {
  auto word = label("Unbreakable").build();
  const auto natural = word->layout({}).size;
  auto shrink = div().css_grid().grid_cols({T::px(1)}).grid_rows({T::px(0)})
      .justify_items(GridAlign::start).align_items(GridAlign::start)
      .child(std::move(word)).build();
  (void)shrink->layout({});
  expect(shrink, 0, {{0, 0}, natural});

  // The containing block for percentages is still the area, even when
  // an auto size on the same alignment would have overflowed it.
  auto definite = div().css_grid().grid_cols({T::px(30)}).grid_rows({T::px(20)})
      .justify_items(GridAlign::start).align_items(GridAlign::start)
      .child(div().w_pct(50).h_pct(50).child(div().size(70, 80))).build();
  (void)definite->layout({});
  expect(definite, 0, {{0, 0}, {15, 10}});

  struct VerticalWord final : StyledElement, GridIntrinsicMeasurement {
    VerticalWord() : StyledElement(Style{}) {}
    float grid_min_content_width(DpiScale) const override { return 25; }
    std::optional<float> grid_min_content_height(DpiScale) const override { return 120; }
    LayoutOutput layout(LayoutInput in) const override {
      const auto size = constrain_size({25, 120}, in.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
  };
  auto vertical = std::make_unique<VerticalWord>();
  vertical->set_grid_placement({.writing_mode = GridWritingMode::vertical_lr});
  auto cross = div().css_grid().grid_cols({T::px(0)}).grid_rows({T::px(80)})
      .justify_items(GridAlign::start).align_items(GridAlign::start)
      .child(std::move(vertical)).build();
  (void)cross->layout({});
  expect(cross, 0, {{0, 0}, {25, 120}});
}

void spanning_flex() {
  // An explicit preferred width contributes to the flexible track bases;
  // a descendant of an auto-sized item does not force the same minimum.
  for (bool fixed : {false, true}) {
    auto item = fixed ? div().col_span(2).w(120).build()
                      : div().col_span(2).child(div().w(120)).build();
    auto g = div().css_grid().w(60).grid_cols({T::fr(), T::fr(2)})
        .grid_rows({T::px(10), T::px(10)})
        .child(std::move(item)).child(div()).child(div()).build();
    (void)g->layout({});
    const float unit = fixed ? 40.0F : 20.0F;
    expect(g, 1, {{0, 10}, {unit, 10}});
    expect(g, 2, {{unit, 10}, {2 * unit, 10}});
  }

  // §12.7.1 must freeze the first track even during intrinsic measurement.
  auto partial = div().css_grid()
      .grid_cols({T::minmax(T::px(80), T::fr(0.5F)), T::minmax(T::px(0), T::fr(0.2F))})
      .grid_rows({T::px(10), T::px(10)})
      .child(div().col_span(2).w(100)).child(div()).child(div()).build();
  const auto output = partial->layout({});
  if (output.size.width != 96) throw std::runtime_error("intrinsic flex freeze");
  expect(partial, 2, {{80, 10}, {3.2F, 10}});
}

void percentage_resolution() {
  auto mixed = div().css_grid().w(200)
      .grid_cols({T::percent(25, -10), T::minmax(T::percent(25, 10), T::percent(35, -5)),
                  T::percent(-20, 50), T::fr()})
      .grid_rows({T::px(12)}).child(div()).child(div()).child(div()).child(div()).build();
  (void)mixed->layout({});
  expect(mixed, 0, {{0, 0}, {40, 12}});
  expect(mixed, 1, {{40, 0}, {65, 12}});
  expect(mixed, 2, {{105, 0}, {10, 12}});
  expect(mixed, 3, {{115, 0}, {85, 12}});

  auto fit = div().css_grid().grid_cols({T::fit_percent(50, 4)})
      .grid_rows({T::px(20), T::px(10)})
      .child(label("red red red red red red").build()).child(div()).build();
  auto reference = label("red red red red red red").build();
  const float natural = reference->layout({}).size.width;
  const auto output = fit->layout({});
  if (output.size.width != natural) throw std::runtime_error("cyclic fit-content width");
  expect(fit, 1, {{0, 20}, {natural / 2 + 4, 10}});
}

void clamped_block_size() {
  // The border box is clamped. Independent auto rows can still overflow;
  // alignment uses the final content box, not the natural row height.
  auto g = div().css_grid().w(20).max_h(10).align_content(GridDistribution::center)
      .child(div().min_h(0).child(div().h(100))).build();
  if (g->layout({}).size.height != 10) throw std::runtime_error("max block size");
  expect(g, 0, {{0, -45}, {20, 100}});
  (void)g->layout({.constraints = {.min_size = {0, 10}, .max_size = {20, 10}}});
  expect(g, 0, {{0, 0}, {20, 10}});

  for (auto track : {T::fr(), T::percent(50), T::fit_percent(50)}) {
    auto dependent = div().css_grid().w(20).max_h(10).grid_rows({track})
        .child(div().min_h(0).child(div().h(100))).build();
    (void)dependent->layout({});
    expect(dependent, 0, {{0, 0}, {20, track.kind == T::Kind::fraction ? 10.0F : 5.0F}});
  }
  auto vertical = div().css_grid().h(20).max_w(10)
      .grid_template(parse_grid_template("writing-mode:vertical-lr").value())
      .child(div().min_w(0).child(div().w(100))).build();
  (void)vertical->layout({});
  expect(vertical, 0, {{0, 0}, {100, 20}});
}

void collapse_and_percent() {
  auto zero = div().css_grid().w_pct(0).child(div().size(24, 12)).build();
  const auto empty = zero->layout({.constraints = {.max_size = {150, 150}}});
  if (empty.size.width != 0) throw std::runtime_error("definite zero width");
  expect(zero, 0, {{0, 0}, {24, 12}});
  auto g = grid().grid_template({.columns = {T::percent(40), T::fr()},
      .rows = {T::px(10), T::px(10)}, .column_gap_percent = 10,
      .row_gap_percent = 25}).size(200, 80)
      .child(div().row_start(2).col_start(2)).build();
  (void)g->layout({});
  expect(g, 0, {{100, 30}, {100, 10}});
  auto collapsed = grid().grid_cols({T::auto_fit(T::px(50))}).gap(12)
      .size(212, 52).child(div().col_start(-2).row_start(1)).build();
  (void)collapsed->layout({});
  expect(collapsed, 0, {{0, 0}, {50, 52}});
}

} // namespace

int main() {
  try {
    constraints();
    repeat_groups();
    auto_repeat();
    intrinsic_tracks();
    spanning_limits();
    intrinsic_spans();
    max_content_minimum();
    automatic_minimum_insets();
    axis_scrollability();
    non_stretched_content();
    spanning_flex();
    percentage_resolution();
    clamped_block_size();
    collapse_and_percent();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
