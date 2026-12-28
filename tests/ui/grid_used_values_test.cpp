#include "grid_test_support.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;
using grid_test::expect;

GridTemplate css(std::string_view text) {
  auto result = parse_grid_template(text);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void zoom() {
  const auto spec = css("grid:fit-content(40px) / repeat(2, minmax(12px, 1fr));"
                        "gap:2px calc(5% + 1px);grid-auto-rows:10px");
  const auto scaled = zoom_grid_template(spec, 2).value();
  if (scaled.rows.at(0).value != 80 || scaled.auto_rows.at(0).value != 20 ||
      scaled.column_gap_percent != 5 || scaled.column_gap != 2 || scaled.row_gap != 4 ||
      scaled.column_repeats.at(0).tracks.at(0).lower != 24 ||
      scaled.column_repeats.at(0).tracks.at(0).value != 1 ||
      zoom_grid_template(spec, -1) || zoom_grid_template(spec, 0))
    throw std::runtime_error("zoom should only scale absolute dimensions");
  const auto grid = div().grid_template(scaled).size(200, 200)
      .child(div().min_h(0).child(div().h(400))).build();
  const auto used = grid_node(grid).layout_grid({}).rows;
  if (used.resolved_css() != "80px" || unzoom_grid_tracks(used, 2).value() != "40px")
    throw std::runtime_error("zoomed track serialization");
}

void tracks() {
  // Grid §7.2.6.1: standalone resolved longhands include implicit
  // tracks even when the explicit listing itself would be "none".
  for (const std::string display : {"grid", "inline-grid"}) {
    auto box = div().grid_template(css("display:" + display +
        ";grid-auto-columns:13px;grid-auto-rows:17px 23px")).child(div()).child(div()).build();
    const auto implicit = grid_node(box).layout_grid({});
    if (implicit.columns.resolved_css() != "13px" || implicit.rows.resolved_css() != "17px 23px")
      throw std::runtime_error("omitted implicit standalone tracks");
  }
  GridElement percent(css("grid-template-columns:minmax(45px, 30%) 15px"),
                      {.base = {.preferred_size = {800, 600}}});
  if (percent.layout_grid({}).columns.resolved_css() != "240px 15px")
    throw std::runtime_error("premature rounding of percentage track");
  auto g = grid().grid_template(css(
      "grid: 10px / [first] repeat(2,[a] 5px [b]) [last]; grid-auto-columns: 20px"))
      .grid_areas({"foo bar"}).child(div().col_start(-4)).child(div().col_start(3)).build();
  const auto state = grid_node(g).layout_grid({});
  if (state.columns.resolved_css() != "20px [first a] 5px [b a] 5px [b last] 20px" ||
      state.columns.explicit_start != 1 || state.columns.explicit_count != 2)
    throw std::runtime_error("resolved columns: " + state.columns.resolved_css());
  if (state.rows.resolved_css() != "10px") throw std::runtime_error("implicit area names leaked");
  const auto& source = grid_node(g).grid_template();
  if (!GridLayout{}.resolved_template_css(source).value().empty() ||
      state.resolved_template_css(source).value() != R"("foo bar" 10px / 20px [first a] 5px [b a] 5px [b last] 20px)")
    throw std::runtime_error("only an expanded repeat can form the named-area shorthand");
  auto check = [](std::string_view decl, std::string_view computed, std::string_view expected) {
    auto box = grid().grid_template(css(decl)).child(div().size(20, 10)).build();
    const auto& node = grid_node(box);
    if (grid_css_value(decl, "grid-template", {}, true).value() != computed)
      throw std::runtime_error("computed shorthand: " + std::string(decl));
    auto actual = node.layout_grid({}).resolved_template_css(node.grid_template()).value();
    if (actual != expected) throw std::runtime_error("resolved shorthand: " + actual);
  };
  check("place-content:start", "none", "10px / 20px");
  check("grid-template-columns:repeat(2, auto)", "none / repeat(2, auto)", "10px / 20px 0px");
  check("grid-template-rows:auto", "auto / none", "10px / 20px");
  check("grid-template:'a b' / 20px", R"("a b" / 20px)", R"("a b" 10px / 20px 0px)");
  if (GridLayout{}.resolved_template_css({}).value() != "none")
    throw std::runtime_error("empty shorthand");

  auto sub = grid().grid_template(css("grid: 10px / [outer] repeat(4, 15px) [end]"))
      .child(grid().grid_template(css(
          "grid-template-columns:subgrid [a] repeat(auto-fill, [b]) [c]"))
          .col_span_full().child(div().col_start("outer").col_end("end"))).build();
  auto layout = grid_node(sub).layout_grid({});
  if (layout.subgrids.at(0).columns.resolved_css() != "subgrid [a] [b] [b] [b] [c]")
    throw std::runtime_error("resolved subgrid included adopted names");
  expect(grid_node(sub).children().front(), 0, {{0, 0}, {60, 10}});
}

void repeated() {
  auto t = css("display:inline-grid;grid-template-columns:10px repeat(auto-fill, 20px);gap:5px");
  auto max = grid().grid_template(t).max_w(94).build();
  auto min = grid().grid_template(t).min_w(91).build();
  if (grid_node(max).layout_grid({}).columns.sizes.size() != 4 ||
      grid_node(min).layout_grid({}).columns.sizes.size() != 5)
    throw std::runtime_error("indefinite auto-repeat bounds");
  auto limit = grid().grid_cols(1).grid_rows(1).size(20, 5)
      .child(div().row_start(1).col_span(9999))
      .child(div().row_start(1).col_span(9999)).build();
  if (grid_node(limit).layout_grid({}).columns.sizes.size() != 9999)
    throw std::runtime_error("unbounded implicit track growth");
}

void intrinsic_repeat() {
  for (bool vertical : {false, true}) {
    auto t = css(vertical
        ? "writing-mode:vertical-lr;inline-size:min-content;"
          "grid-template-columns:repeat(auto-fit,20px) minmax(min-content,40px)"
        : "inline-size:max-content;"
          "grid-template-columns:repeat(auto-fill,20px) minmax(min-content,40px)");
    auto g = grid().grid_template(t).p(4)
        .child(div().col_start(1).col_end(-1).size(vertical ? 10 : 100, vertical ? 100 : 10))
        .child(div().absolute().col_start(-2).col_end(-1).w_pct(100).h_pct(100)).build();
    auto layout = grid_node(g).layout_grid({});
    if (layout.columns.resolved_css() != "20px 20px 20px 40px")
      throw std::runtime_error("intrinsic repeat: " + layout.columns.resolved_css());
    // The last negative line must refer to the rebuilt grid, not the probe.
    if (vertical) expect(g, 1, {{0, 64}, {18, 40}});
    else expect(g, 1, {{64, 0}, {40, 18}});
  }
}

void interpolation() {
  const auto a = css("grid: 10px / repeat(2, minmax(10px, 1fr)) 20px; gap:10px");
  const auto b = css("grid: 20px 30px / repeat(2, minmax(20px, 3fr)) 50%; gap:10%");
  const auto mid = interpolate_grid(a, b, 0.5F);
  auto g = grid().grid_template(mid).size(200, 100).build();
  auto result = grid_node(g).layout_grid({});
  if (result.columns.resolved_css() != "55px 55px 60px" ||
      result.rows.resolved_css() != "20px 30px")
    throw std::runtime_error("interpolated track or gap: " + result.columns.resolved_css());
  if (mid.column_repeats.front().tracks.front().value != 2 ||
      mid.column_repeats.front().tracks.front().lower != 15)
    throw std::runtime_error("minmax interpolation");
  auto c = css("grid-template-columns: repeat(3, minmax(20px, 3fr)) 50%");
  if (interpolate_grid(a, c, 0.3F).column_repeats.front().tracks.front().value != 1)
    throw std::runtime_error("mismatched repeat must switch discretely");
}

void extrapolation() {
  const auto a = css("grid-template-columns: 10px 0.5fr; grid-auto-rows: 10px");
  const auto b = css("grid-template-columns: 20% 1.5fr; grid-auto-rows: 40px");
  const auto left = interpolate_grid(a, b, -1);
  const auto right = interpolate_grid(a, b, 2);
  if (left.columns[0].offset != 20 || left.columns[0].value != -20 ||
      right.columns[0].offset != -10 || right.columns[0].value != 40 ||
      left.columns[1].value != 0 || right.columns[1].value != 2.5F)
    throw std::runtime_error("easing extrapolation or negative flex factor");
  if (interpolate_grid(a, b, 0.4F).auto_rows.front().value != 22 ||
      interpolate_grid(a, b, 0.5F).auto_rows.front().value != 25)
    throw std::runtime_error("Grid §7.6 interpolates matching implicit sizes");
  auto start = parse_grid_placement("grid-row-start:1; order:-3").value();
  auto end = parse_grid_placement("grid-row-start:5; order:0").value();
  auto half = interpolate_grid_placement(start, end, 0.5F);
  if (half.row.start != 5 || half.order != -1)
    throw std::runtime_error("discrete placement vs integer order");
}

void incompatible_repeats() {
  const auto a = css("grid-template-rows: 1fr repeat(2, 10px) 1fr");
  const auto b = css("grid-template-rows: 3fr repeat(3, 20px) 3fr");
  const auto c = css("grid-template-rows: 3fr repeat(2, 20px 30px) 3fr");
  for (const auto& other : {b, c}) {
    if (interpolate_grid(a, other, 0.3F).rows.front().value != 1 ||
        interpolate_grid(a, other, 0.5F).rows.front().value != 3)
      throw std::runtime_error("incompatible repeat must switch the whole axis");
  }
  const auto x = css("grid-template-rows: 10px repeat(auto-fill, 20px)");
  const auto y = css("grid-template-rows: 20px repeat(auto-fill, 40px)");
  if (interpolate_grid(x, y, 0.6F).rows.front().value != 20)
    throw std::runtime_error("auto-repeat must be discrete");
}

void composition() {
  const auto base = css("grid-template-rows: 10% repeat(2, minmax(5px, 1fr))");
  const auto a = css("grid-template-rows: 100px repeat(2, minmax(5px, 2fr))");
  const auto b = css("grid-template-rows: 20% repeat(2, minmax(15px, auto))");
  const auto mid = interpolate_grid(add_grid(base, a), add_grid(base, b), 0.5F);
  const auto& pair = mid.row_repeats.front().tracks.front();
  if (mid.rows.front().value != 20 || mid.rows.front().offset != 50 ||
      pair.lower != 15 || pair.maximum != GridTrack::Kind::automatic)
    throw std::runtime_error("additive minmax or percentage keyframe");
  const auto replaced = interpolate_grid(add_grid(base, a), b, 0.5F);
  if (replaced.rows.front().value != 15 ||
      add_grid(base, css("grid-template-rows:none")).rows.size() != 0)
    throw std::runtime_error("replace endpoint or incompatible underlying value");
}

void math() {
  const auto options = parse_grid_template(
      "grid: 1fr / calc(2em + 3ex) min(2rem, 30px) calc(25% + 10vw) "
      "clamp(10px, 2 * 3px, 16px) 1fr",
      {.em = 12, .rem = 12, .ex = 4, .viewport_width = 500});
  auto g = grid().grid_template(options.value()).size(200, 100).build();
  if (grid_node(g).layout_grid({}).columns.resolved_css() != "36px 24px 100px 10px 30px")
    throw std::runtime_error("length math");
  for (auto value : {"calc(1fr + 2px)", "calc(1px + 2)", "calc(1px / 0)",
                     "min(1,5%)", "calc(1px * 2em)"}) {
    if (parse_grid_template(std::string("grid-auto-rows:") + value))
      throw std::runtime_error(value);
  }
}

void inline_size() {
  const auto size = [](GridInlineSizing mode, float available) {
    auto t = GridTemplate::css();
    t.inline_sizing = mode;
    t.columns = {GridTrack::fr()};
    auto g = grid().grid_template(t).child(label("word word word word").build()).build();
    return g->layout({.constraints = {.max_size = {available, 1000}}}).size;
  };
  const auto min = size(GridInlineSizing::min_content, 500);
  const auto max = size(GridInlineSizing::max_content, 5);
  const float fit = (min.width + max.width) / 2;
  if (!(min.width > 0 && max.width > min.width &&
        size(GridInlineSizing::fit_content, fit).width == fit &&
        size(GridInlineSizing::inline_grid, 500).width == max.width &&
        size(GridInlineSizing::automatic, 500).width == 500))
    throw std::runtime_error("intrinsic inline sizing");
  auto outer = div().css_grid().grid_cols(1).w(fit)
      .child(div().css_grid().child(label("word word word word").build())).build();
  (void)outer->layout({});
  const auto w = grid_node(outer).children()[0]->layout_bounds()->size.width;
  if (w != fit) throw std::runtime_error("nested grid min-content contribution");
}

void block_size() {
  for (bool vertical : {false, true}) {
    auto size = [vertical](std::string_view mode, float available) {
      auto t = css(std::string("grid: minmax(10px,40px) / 12px;block-size:") +
                   std::string(mode));
      if (vertical) t.writing_mode = GridWritingMode::vertical_rl;
      auto g = grid().grid_template(t).p(2).build();
      const auto box = g->layout({.constraints = {.max_size = {available, available}}}).size;
      return vertical ? box.width : box.height;
    };
    // min-content is an intrinsic constraint only on the inline axis.
    if (size("min-content", 80) != 44 || size("max-content", 80) != 44 ||
        size("fit-content", 29) != 29)
      throw std::runtime_error("intrinsic block size");
  }
}

void overflow() {
  // The reachable side of an overflowing track includes end padding,
  // even for an unoccupied track. Ignore the grid's own margins.
  for (const std::string direction : {"ltr", "rtl"}) {
    auto g = grid().grid_template(css("grid:100px 100px / 50px 50px;"
        "place-content:center;direction:" + direction)).size(20, 90).p(30).m(4).build();
    auto size = grid_node(g).layout_grid({}).scroll_size;
    if (size.width != 120 || size.height != 205)
      throw std::runtime_error("scrollable tracks and padding");
  }
  auto vertical = grid().grid_template(css("grid:90px / 130px;writing-mode:vertical-rl;"
      "direction:rtl;place-content:safe end")).size(30, 40).p(3).build();
  auto extent = grid_node(vertical).layout_grid({}).scroll_size;
  if (extent.width != 96 || extent.height != 136)
    throw std::runtime_error("vertical scroll size");
  auto flow = grid().grid_template(css("grid:10px / 10px")).size(20, 30).p(5)
      .child(div().size(70, 10).m(2)).child(div().absolute().top(90).size(10, 15)).build();
  auto layout = grid_node(flow).layout_grid({});
  if (layout.scroll_size.width != 84 || layout.scroll_size.height != 105 ||
      layout.columns.sizes.at(0) != 10 || layout.box.size.width != 30)
    throw std::runtime_error("item overflow changed layout or padded absolute child");
}

void transformed_overflow() {
  auto box = grid().grid_template(css("grid:10px / 10px")).size(30, 30)
      .child(div().size(10, 10)).build();
  const auto& node = grid_node(box);
  auto& item = dynamic_cast<StyledElement&>(*node.children()[0]);
  const auto check = [&](float w, float h) {
    const auto result = node.layout_grid({});
    if (result.scroll_size.width != w || result.scroll_size.height != h ||
        result.columns.sizes.at(0) != 10 || result.rows.sizes.at(0) != 10)
      throw std::runtime_error("transformed scroll overflow");
    grid_test::expect(box, 0, {{0, 0}, {10, 10}});
  };
  check(30, 30);
  item.set_inline_style({.transform = AffineTransform::translation(70, 40)});
  check(80, 50);
  item.set_inline_style({});
  check(30, 30);
  item.children().push_back(div().style(Style{}.with_transform(
      AffineTransform::translation(40, 60))).size(5, 5).build());
  item.set_inline_style({.transform = AffineTransform::scale(2, 1)});
  check(90, 65);
}

void fragments() {
  auto g = grid().grid_template(css("grid:repeat(4, 30px) / 50px")).p(5)
      .child(div().row_start(1).grid_breaks({.before = GridBreak::avoid}))
      .child(div().row_start(2).row_span(2).grid_breaks({.avoid_inside = true}))
      .child(div().row_start(4).grid_breaks({.before = GridBreak::force,
                                            .after = GridBreak::force})).build();
  const auto state = grid_node(g).layout_grid({});
  const auto pages = state.fragments(65).value();
  if (pages.size() != 3 || pages[0].clip.size.height != 30 ||
      pages[1].clip.size.height != 60 || pages[1].clip.origin.y != 35 ||
      !pages[1].forced_after || pages[1].remaining != 30 ||
      pages[2].block_offset != 90 || pages[2].remaining != 0 ||
      state.row_breaks.front() != GridBreak::avoid ||
      state.row_breaks.back() != GridBreak::force || state.fragments(0))
    throw std::runtime_error("break propagation or continuation");
  auto v = grid().grid_template(css("grid:100px / 10px; writing-mode:vertical-rl")).build();
  auto split = grid_node(v).layout_grid({}).fragments(40).value();
  if (split.size() != 3 || split[0].clip.origin.x != 60 || split[1].clip.origin.x != 20 ||
      split[2].clip.origin.x != 0 || split[2].clip.size.width != 20)
    throw std::runtime_error("vertical oversized row");
}

} // namespace

int main() {
  try {
    tracks();
    zoom();
    repeated();
    intrinsic_repeat();
    interpolation();
    extrapolation();
    incompatible_repeats();
    composition();
    math();
    inline_size();
    block_size();
    overflow();
    transformed_overflow();
    fragments();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
