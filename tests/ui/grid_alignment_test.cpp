#include "grid_test_support.hpp"
#include "cgpui/ui/element_button_nodes.hpp"
#include "cgpui/ui/element_choice_nodes.hpp"
#include "cgpui/ui/element_slider_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;
using T = GridTrack;

void alignment() {
  auto g = grid().grid_cols({T::repeat(2, T::px(40))}).grid_rows({T::px(30)})
      .size(200, 80).justify_content(GridDistribution::space_evenly)
      .align_content(GridDistribution::center).justify_items(GridAlign::end)
      .align_items(GridAlign::center)
      .child(div().size(10, 12))
      .child(div().size(20, 20).align_self(GridAlign::end)
                  .justify_self(GridAlign::center)).build();
  (void)g->layout({});
  expect(g, 0, {{70, 34}, {10, 12}});
  expect(g, 1, {{130, 35}, {20, 20}});
}

void subject_axes() {
  auto t = parse_grid_template("grid:20px / 20px 20px; place-items:self-start;"
                               "place-content:flow-end flow-start").value();
  auto a = parse_grid_placement("writing-mode:vertical-rl;direction:rtl").value();
  auto b = parse_grid_placement("direction:rtl; place-self: flow-end flow-start").value();
  auto g = grid().grid_template(t).size(60, 50)
      .child(div().size(8, 12).grid_placement(a))
      .child(div().size(8, 12).grid_placement(b)).build();
  (void)g->layout({});
  expect(g, 0, {{12, 38}, {8, 12}});
  expect(g, 1, {{20, 38}, {8, 12}});
}

void opposite_baselines() {
  auto rl = parse_grid_placement("writing-mode:vertical-rl").value();
  auto g = grid().grid_template(parse_grid_template(
      "grid:repeat(3,20px) / 100px;justify-items:baseline").value())
      .child(div().w(50))
      .child(div().w(20).grid_placement(rl))
      .child(div().w(30).grid_placement(rl)).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {50, 20}});
  expect(g, 1, {{70, 20}, {20, 20}});
  expect(g, 2, {{70, 40}, {30, 20}});
  auto cyclic = grid().grid_template(parse_grid_template(
      "grid:20px 20px / auto;justify-items:baseline").value())
      .child(div().w(50).grid_placement(rl))
      .child(div().w_pct(200).grid_placement(rl)).build();
  (void)cyclic->layout({});
  expect(cyclic, 1, {{0, 20}, {100, 20}});
}

struct Probe : StyledElement, GridIntrinsicMeasurement {
  explicit Probe(Style s = {}) : StyledElement(s) {}
  float grid_min_content_width(DpiScale) const override { return 40; }
  std::optional<float> grid_baseline(Size, DpiScale, bool, bool width) const override {
    return width ? 10.0F : 20.0F;
  }
  LayoutOutput layout(LayoutInput input) const override {
    const auto size = constrain_size({40, 30}, input.constraints);
    set_layout_bounds({.size = size});
    return {.size = size};
  }
};

void shared_baselines() {
  auto g = grid().grid_template(parse_grid_template(
      "grid:100px 100px / 80px 80px; place-items:baseline").value())
      .child(std::make_unique<Probe>()).child(div().w(20).h_pct(50))
      .child(div().size(15, 15)).build();
  (void)g->layout({});
  expect(g, 0, {{0, 30}, {40, 30}});
  expect(g, 1, {{80, 0}, {20, 50}});
  expect(g, 2, {{10, 100}, {15, 15}});
  auto flexible = grid().grid_template(parse_grid_template(
      "grid:minmax(0px,1fr) / 80px 80px;align-items:baseline").value())
      .child(std::make_unique<Probe>(Style{}.with_height_percent(50)))
      .child(div().size(15, 80)).build();
  (void)flexible->layout({});
  // Grid §11.4: indefinite flex is intrinsic. The fixed first-line
  // offset does not make the percentage height independent.
  expect(flexible, 0, {{0, 0}, {80, 40}});
  expect(flexible, 1, {{80, 0}, {15, 80}});
  (void)flexible->layout({.constraints = {.min_size = {160, 90}, .max_size = {160, 90}}});
  expect(flexible, 0, {{0, 60}, {80, 45}});
  expect(flexible, 1, {{80, 0}, {15, 80}});
}

void dominant_baselines() {
  struct Run final : StyledElement, GridIntrinsicMeasurement {
    Run() : StyledElement(Style{.preferred_size={40, 40}}) {
      set_grid_placement(parse_grid_placement("writing-mode:vertical-rl").value());
    }
    float grid_min_content_width(DpiScale) const override { return 40; }
    std::optional<float> grid_alignment_baseline(
        Size, DpiScale, bool last, bool width, GridBaselineKind kind) const override {
      if (!width) return {};
      return kind == GridBaselineKind::central ? (last ? 10.F : 30.F) : (last ? 4.F : 24.F);
    }
  };
  for (auto orientation : {"mixed", "sideways", "upright"}) {
    const auto css = std::string("display:inline-grid;writing-mode:vertical-rl;text-orientation:") + orientation;
    auto root = grid().grid_template(parse_grid_template(css).value()).child(std::make_unique<Run>()).build();
    (void)root->layout({});
    const auto& box = grid_test::grid_node(root);
    const bool sideways = std::string_view(orientation) == "sideways";
    if (box.block_baseline() != (sideways ? 24 : 30) || box.block_baseline(true) != (sideways ? 4 : 10))
      throw std::runtime_error("incorrect first or last dominant baseline");
  }
  // CSS Inline §4.1: the horizontal Grid establishes an alphabetic
  // dominant baseline even for vertical lines aligned in a column.
  for (auto orientation : {"mixed", "sideways"}) {
    auto probe = std::make_unique<Probe>();
    probe->set_grid_placement(parse_grid_placement("writing-mode:vertical-rl").value());
    const auto css = std::string("display:inline-grid;grid:40px 40px / auto;"
                                 "justify-items:baseline;text-orientation:") + orientation;
    auto g = grid().grid_template(parse_grid_template(css).value())
        .child(std::make_unique<Run>()).child(std::move(probe)).build();
    (void)g->layout({});
    expect(g, 0, {{0, 0}, {40, 40}});
    expect(g, 1, {{14.F, 40}, {40, 40}});
  }
}

void orthogonal_synthesis() {
  struct Vertical : StyledElement, GridIntrinsicMeasurement {
    Vertical() : StyledElement(Style{}) {
      set_grid_placement(parse_grid_placement("writing-mode:vertical-lr").value());
    }
    float grid_min_content_width(DpiScale) const override { return 20; }
    std::optional<float> grid_min_content_height(DpiScale) const override { return 60; }
    LayoutOutput layout(LayoutInput input) const override {
      const auto size = constrain_size({20, 200}, input.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
  };
  auto g = grid().grid_template(parse_grid_template(
      "grid:auto / 80px 80px;align-items:baseline").value())
      .child(std::make_unique<Probe>()).child(std::make_unique<Vertical>()).build();
  (void)g->layout({});
  expect(g, 0, {{0, 50}, {80, 30}});
  expect(g, 1, {{80, 0}, {80, 70}});
}

void writing_modes() {
  auto g = grid().grid_template({.columns = {T::px(25), T::fr()},
      .rows = {T::px(20), T::fr()},
      .writing_mode = GridWritingMode::vertical_rl, .rtl = true})
      .size(80, 100).child(div()).child(div()).child(div()).build();
  (void)g->layout({});
  expect(g, 0, {{60, 75}, {20, 25}});
  expect(g, 1, {{60, 0}, {20, 75}});
  expect(g, 2, {{0, 75}, {60, 25}});
}

void absolute() {
  auto g = grid().grid_cols(3).grid_rows(2).size(160, 85).gap(5).p(7)
      .child(div().absolute().size(10, 10).left(3).top(2)
                  .col_start(2).col_end(3).row_start(2))
      .child(div().absolute().size(10, 12).right(1).bottom(2)
                  .col_start(1).col_end(3).row_start(1).row_end(2))
      .child(div()).build();
  (void)g->layout({});
  expect(g, 0, {{65, 54}, {10, 10}});
  expect(g, 1, {{101, 33}, {10, 12}});
  expect(g, 2, {{7, 7}, {50, 40}});
}

void css_defaults() {
  auto g = div().css_grid().grid_cols(2).grid_rows(1).size(100, 50)
      .child(div().size(75, 12).grid_auto_margins({.top = true, .bottom = true}))
      .child(div().size(10, 5).grid_auto_margins({.left = true})).build();
  (void)g->layout({});
  expect(g, 0, {{0, 19}, {75, 12}});
  expect(g, 1, {{90, 0}, {10, 5}});
  auto constrained = div().css_grid().grid_cols({T::px(30), T::fr()})
      .grid_rows(1).h(25)
      .child(div().w(50).justify_self(GridAlign::safe_end))
      .child(div().w_pct(50).align_self(GridAlign::start).h(15)).build();
  (void)constrained->layout({.constraints = {.max_size = {190, 300}}});
  expect(constrained, 0, {{0, 0}, {50, 25}});
  expect(constrained, 1, {{30, 0}, {80, 15}});
}

void positioning() {
  auto g = div().css_grid().size(100, 80).p(10).grid_cols(2).grid_rows(2)
      .child(div().absolute().left(0).right(0).top(0).bottom(0)
          .grid_placement(parse_grid_placement("grid-area:2 / 2 / span 1 / span 1").value()))
      .child(div().absolute().right(0).bottom(0).size(12, 7))
      .child(div().absolute().col_start(3).left(0).right(0).top(0).h(5))
      .child(div().absolute().col_start(2).col_end(2).left(0).right(0).top(0).h(5))
      .child(div().left(0).right(20).bottom(3).size(12, 7))
      .child(div().absolute().col_start(2).col_end(3).row_start(1)
          .inset({}).size(10, 10).grid_auto_margins({.left=true, .right=true}))
      .child(div().absolute().col_start(2).left(0).right(0).top(0).h(5)).build();
  (void)g->layout({});
  expect(g, 0, {{60, 50}, {50, 40}});
  expect(g, 1, {{108, 93}, {12, 7}});
  expect(g, 2, {{110, 0}, {10, 5}});
  // §8.3.1: coincident lines give a one-track span, whereas an auto
  // end reaches the padding edge (§10.1), ten pixels farther here.
  expect(g, 3, {{60, 0}, {50, 5}});
  expect(g, 4, {{10, 7}, {12, 7}});
  expect(g, 5, {{80, 10}, {10, 10}});
  expect(g, 6, {{60, 0}, {60, 5}});
  auto rtl = parse_grid_template("direction:rtl; grid: 40px / 50px;"
                                 "justify-content:left; justify-items:right").value();
  auto reverse = grid().grid_template(rtl).size(100, 40)
      .child(div().size(10, 20)).child(div().absolute().size(10, 10)).build();
  (void)reverse->layout({});
  expect(reverse, 0, {{40, 0}, {10, 20}});
  expect(reverse, 1, {{90, 0}, {10, 10}});
}

void absolute_percentage_basis() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{1}, .logical_size = {40, 20}};
  auto photo = image(asset).style(Style{}.with_percentage_size({.width = 50})).build();
  photo->set_position(Position::absolute);
  photo->set_inset({.left = 40});
  auto g = div().css_grid().size(100, 80).p(10).grid_cols(2).grid_rows(2)
      .child(div().absolute().w_pct(100).h_pct(50).left(30).top(20))
      .child(div().absolute().col_start(2).col_end(3).row_start(1).row_end(2)
          .w_pct(50).h_pct(50).right(-5).bottom(-3))
      .child(div().absolute().left(30).right(20).top(20).bottom(10))
      .child(std::move(photo)).build();
  (void)g->layout({});
  expect(g, 0, {{30, 20}, {120, 50}});
  expect(g, 1, {{90, 33}, {25, 20}});
  expect(g, 2, {{30, 20}, {70, 70}});
  expect(g, 3, {{40, 0}, {60, 30}});
}

void external_containing_block() {
  GridPlacement p{.external_containing_block = Rect{{-20, -30}, {200, 300}}};
  auto g = div().css_grid().size(100, 80).padding({10, 15, 20, 25})
      .align_items(GridAlign::center).justify_items(GridAlign::end)
      .child(div().absolute().grid_placement(p).w_pct(25).h_pct(10))
      .child(div().absolute().grid_placement(p).left(0).bottom(10).size(10, 30))
      .child(div().absolute().grid_placement(p).right(20).size(10, 20)).build();
  (void)g->layout({});
  expect(g, 0, {{75, 35}, {50, 30}});
  expect(g, 1, {{-20, 230}, {10, 30}});
  expect(g, 2, {{150, 40}, {10, 20}});
}

void replaced_and_zero() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{1}, .logical_size = {40, 20}};
  auto g = div().css_grid().grid_cols(2).w(200)
      .child(image(asset).style(Style{}.with_preferred_size({80, 0})).build())
      .child(image(asset).style(Style{}.with_preferred_size({0, 10})).build()).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {80, 40}});
  expect(g, 1, {{100, 0}, {20, 10}});
  auto z = div().css_grid().grid_cols(2).size(100, 30)
      .child(div().min_w(0).child(div().w(120)))
      .child(div().w(0).h(15).child(div().w(80))).build();
  (void)z->layout({});
  expect(z, 0, {{0, 0}, {50, 30}});
  expect(z, 1, {{50, 0}, {0, 15}});
  auto empty = div().css_grid().size(0, 0).child(div().size(50, 30)).build();
  auto layout = empty->layout({});
  if (layout.size.width || layout.size.height) throw std::runtime_error("authored zeros");
}

void percentage_images() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{1}, .logical_size = {500, 250}};
  const auto image_style = Style{}.with_percentage_size({.width = 100});
  auto g = div().css_grid().w(200).child(image(asset).style(image_style).build()).build();
  auto fitted = grid_test::grid_node(g).layout_grid({});
  if (fitted.columns.resolved_css() != "200px" || fitted.rows.resolved_css() != "100px")
    throw std::runtime_error("cyclic percentage forced intrinsic image width");
  expect(g, 0, {{0, 0}, {200, 100}});
  // The maximum, not just the preferred size, can be cyclic. It must
  // reduce the minimum contribution even with a definite preferred size.
  auto capped = div().css_grid().w(100)
      .child(image(asset).style(Style{}.with_preferred_size({200, 0})).build()).build();
  auto& img = grid_test::grid_node(capped).children().front();
  img->set_grid_placement(parse_grid_placement("max-width:100%").value());
  if (grid_test::grid_node(capped).layout_grid({}).columns.resolved_css() != "100px")
    throw std::runtime_error("cyclic maximum forced image width");
  expect(capped, 0, {{0, 0}, {100, 50}});
  auto min = div().css_grid().w(20).grid_cols({T::min_content()})
      .child(image(asset).style(image_style.with_min_size({0, 30})
          .with_padding({5, 4, 2, 3})).build()).build();
  if (grid_test::grid_node(min).layout_grid({}).columns.resolved_css() != "53px")
    throw std::runtime_error("image min-content lost transferred minimum or padding");
  auto max = div().css_grid().w(20).grid_cols({T::max_content()})
      .child(image(asset).style(image_style).build()).build();
  if (grid_test::grid_node(max).layout_grid({}).columns.resolved_css() != "500px")
    throw std::runtime_error("cyclic percentage changed image max-content");
  auto y = div().css_grid().h(70)
      .child(image(asset).style(Style{}.with_percentage_size({.height = 100})).build()).build();
  (void)y->layout({});
  expect(y, 0, {{0, 0}, {140, 70}});
}

// A replaced item with a definite inline-size percentage can change its
// orthogonal track's intrinsic contribution after the inline tracks fit.
void orthogonal_images() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{2}, .logical_size = {200, 400}};
  for (const auto mode : {"vertical-lr", "vertical-rl"}) {
    auto spec = parse_grid_template("align-items:baseline;writing-mode:" + std::string(mode)).value();
    for (const auto css : {"max-height:50%", "aspect-ratio:auto 1/2;max-height:50%", ""}) {
      auto photo = image(asset).style(*css ? Style{} :
          Style{}.with_percentage_size({.height = 50})).build();
      photo->set_grid_placement(parse_grid_placement(css).value());
      auto box = div().grid_template(spec).h(300).child(std::move(photo)).build();
      const auto state = grid_test::grid_node(box).layout_grid({});
      if (state.box.size.width != 75 || state.rows.resolved_css() != "75px")
        throw std::runtime_error("stale transferred image width: " + state.rows.resolved_css());
      expect(box, 0, {{0, 0}, {75, 150}});
    }
  }
}

void preferred_ratios() {
  for (auto mode : {"", "writing-mode:vertical-rl;"}) {
    auto p = parse_grid_placement(std::string(mode) + "aspect-ratio:1/2;justify-self:center");
    auto g = div().css_grid().size(24, 32)
        .child(div().h_pct(100).grid_placement(p.value())).build();
    (void)g->layout({});
    expect(g, 0, {{4, 0}, {16, 32}});
  }
  auto g = div().css_grid().size(24, 32)
      .child(div().h_pct(100).grid_placement({.aspect_ratio = GridAspectRatio{1, 2}})).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {24, 48}});
  auto nested = div().css_grid().grid_cols({T::auto_size(), T::auto_size()})
      .justify_content(GridDistribution::start)
      .child(div().css_grid().subgrid_cols().subgrid_rows()
          .child(div().grid_placement(
              parse_grid_placement("aspect-ratio:3/2;align-self:stretch").value())))
      .child(div().size(10, 80)).build();
  (void)nested->layout({});
  expect(nested, 0, {{0, 0}, {120, 80}});
  expect(nested, 1, {{120, 0}, {10, 80}});
  auto photos = div().css_grid().grid_cols(2).w(200);
  for (auto css : {"aspect-ratio:1", "aspect-ratio:1 auto"}) {
    auto child = image(ImageAssetDescriptor{.id = ImageAssetId{2}, .logical_size = {40, 20}})
        .style(Style{}.with_preferred_size({60, 0})).build();
    child->set_grid_placement(parse_grid_placement(css).value());
    photos = std::move(photos).child(std::move(child));
  }
  auto root = std::move(photos).build();
  (void)root->layout({});
  expect(root, 0, {{0, 0}, {60, 60}});
  expect(root, 1, {{100, 0}, {60, 30}});
}

void range_alignment() {
  StyleState fixed;
  fixed.base.preferred_size = {75, 10};
  auto g = grid().grid_template(parse_grid_template(
      "display:grid;grid:40px / 150px 150px;place-items:stretch").value())
      .child(std::make_unique<SliderElement>("fixed", fixed, 0, 100, 50, 1))
      .child(std::make_unique<SliderElement>("auto", StyleState{}, 0, 100, 50, 1)).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {75, 10}});
  expect(g, 1, {{150, 0}, {150, 40}});
}

void form_control_alignment() {
  StyleState fixed;
  fixed.base.preferred_size = {35, 10};
  fixed.base.padding = {2, 1, 2, 1};
  fixed.base.margin = {3, 2, 3, 2};
  for (auto alignment : {"normal", "stretch"}) {
    const auto css = std::string("grid:40px / repeat(4,60px);place-items:") + alignment;
    auto g = grid().grid_template(parse_grid_template(css).value())
        .child(std::make_unique<ButtonElement>("fixed", fixed))
        .child(std::make_unique<ToggleControlElement>(ToggleControlKind::radio, "fixed", fixed, false))
        .child(std::make_unique<ButtonElement>("auto", StyleState{}))
        .child(std::make_unique<ToggleControlElement>(ToggleControlKind::checkbox, "auto", StyleState{}, false))
        .build();
    (void)g->layout({});
    expect(g, 0, {{0, 0}, {41, 20}});
    expect(g, 1, {{60, 0}, {41, 20}});
    expect(g, 2, {{120, 0}, {60, 40}});
    expect(g, 3, {{180, 0}, {60, 40}});
  }
}

void baselines() {
  auto g = grid().grid_cols(2).w(100).align_items(GridAlign::baseline)
      .child(div().size(12, 12)).child(div().size(18, 30)).build();
  (void)g->layout({});
  expect(g, 0, {{0, 18}, {50, 12}});
  expect(g, 1, {{50, 0}, {50, 30}});
}

} // namespace

int main() {
  try {
    alignment();
    subject_axes();
    shared_baselines();
    dominant_baselines();
    opposite_baselines();
    orthogonal_synthesis();
    css_defaults();
    writing_modes();
    absolute();
    positioning();
    absolute_percentage_basis();
    external_containing_block();
    replaced_and_zero();
    percentage_images();
    orthogonal_images();
    preferred_ratios();
    range_alignment();
    form_control_alignment();
    baselines();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
