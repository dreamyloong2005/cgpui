#include "grid_test_support.hpp"
#include "cgpui/ui/grid_positioning_host.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

class InlineItem final : public StyledElement, public GridPositioningHost {
 public:
  InlineItem() : StyledElement(Style{}) {
    set_grid_placement({.column = {.start = 2}, .row = {.start = 1}});
    children().push_back(div().absolute().size(13, 17).col_start(1).build());
    children().push_back(div().absolute().size(13, 17).col_start(1).col_end(2).right(5).build());
    children().push_back(div().absolute().row_start(1).row_end(2).inset({}).col_start(2).build());
  }
  std::optional<Point> grid_static_position(const Element&) const override { return Point{7, 8}; }
};

void grid_containing_block() {
  auto inline_item = std::make_unique<InlineItem>();
  const auto& children = inline_item->children();
  auto g = div().css_grid().grid_cols(2).grid_rows({GridTrack::px(60)}).p(10)
      .child(std::move(inline_item)).build();
  for (float w : {200.0F, 320.0F}) {
    const auto snapshot = grid_test::grid_node(g).layout_grid(
        {.constraints = {.min_size = {w + 20, 0}, .max_size = {w + 20, 500}}});
    if (snapshot.columns.sizes.size() != 2 || snapshot.rows.sizes.size() != 1)
      throw std::runtime_error("absolute descendant changed tracks");
    const auto check = [&](int n, float x, float y, float width, float height) {
      const auto r = children.at(n)->layout_bounds().value();
      if (r.origin.x != x || r.origin.y != y || r.size.width != width || r.size.height != height)
        throw std::runtime_error("absolute descendant " + std::to_string(n) + ": " +
            std::to_string(r.origin.x) + ", " + std::to_string(r.origin.y) + " " +
            std::to_string(r.size.width) + "x" + std::to_string(r.size.height));
    };
    check(0, w / 2 + 17, 18, 13, 17);
    check(1, w / 2 - 8, 18, 13, 17);
    check(2, w / 2 + 10, 10, w / 2 + 10, 60);
    g->offset_layout({4, 9});
    check(0, w / 2 + 21, 27, 13, 17);
  }
}
// The hypothetical position can be on either side of the placed area.
// Only fit-content is inset; a percentage still uses the full track.
void anchored_shrink_to_fit() {
  struct Run final : StyledElement, GridIntrinsicMeasurement {
    Run() : StyledElement(Style{}) {
      set_position(Position::absolute);
      set_grid_placement(parse_grid_placement("grid-column:2/3").value());
    }
    float grid_min_content_width(DpiScale) const override { return 10; }
    LayoutOutput layout(LayoutInput input) const override {
      const auto size = constrain_size({60, 10}, input.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
  };
  struct Host final : StyledElement, GridPositioningHost {
    Host() : StyledElement(Style{}, std::make_unique<Run>()) {}
    float start = 0;
    bool right = false;
    std::optional<Point> grid_static_position(const Element&) const override { return Point{start, 1}; }
    bool grid_static_from_right(const Element&) const override { return right; }
  };
  for (bool rtl : {false, true}) {
    auto spec = parse_grid_template("grid:20px / 10px 33px").value();
    spec.rtl = rtl;
    auto host = std::make_unique<Host>();
    auto& h = *host;
    h.right = rtl;
    auto g = div().grid_template(spec).size(43,20).p(2).child(std::move(host)).build();
    for (float delta : {3.f, 12.f, 38.f}) {
      h.start = rtl ? 10 - delta : delta;
      (void)g->layout({});
      const float w = std::max(10.f, 43 - delta);
      const auto r = h.children().front()->layout_bounds().value();
      if (r.origin.x != 2 + (rtl ? 43 - delta - w : delta) || r.size.width != w || r.origin.y != 3)
        throw std::runtime_error("incorrect static margin-edge fit");
    }
  }
}

void overflow_alignment() {
  const auto grid = parse_grid_template("grid:2px / 4px").value();
  const auto margins = parse_grid_placement("margin:auto").value();
  for (bool rtl : {false, true}) {
    auto spec = grid;
    spec.rtl = rtl;
    auto g = div().grid_template(spec).size(4, 2)
        .child(div().absolute().size(8, 6).justify_self(GridAlign::last_baseline)
              .align_self(GridAlign::last_baseline))
        .child(div().absolute().size(8, 6).align_self(GridAlign::safe_end))
        .child(div().absolute().size(8, 6).grid_placement(margins).inset({}))
        .child(div().absolute().size(8, 6).grid_placement(
            parse_grid_placement("margin-left:auto;margin-top:auto").value()).inset({}))
        .child(div().absolute().size(8, 6).grid_placement(
            parse_grid_placement("place-self:unsafe self-end").value()))
        .build();
    (void)g->layout({});
    // Align §§4.2, 4.4.1.2: last baseline falls back to safe self-end.
    // With no space even in the original CB that becomes container start.
    grid_test::expect(g, 0, {{rtl ? -4.f : 0.f, 0}, {8, 6}});
    grid_test::expect(g, 1, {{rtl ? -4.f : 0.f, 0}, {8, 6}});
    grid_test::expect(g, 2, {{rtl ? -4.f : 0.f, -2}, {8, 6}});
    grid_test::expect(g, 3, {{-4, -4}, {8, 6}});
    grid_test::expect(g, 4, {{rtl ? 0.f : -4.f, -4}, {8, 6}});
  }
}

void safe_grid_area() {
  const auto tracks = parse_grid_template("grid:3px 14px 3px / 2px 20px 2px").value();
  const auto place = parse_grid_placement(
      "grid-area:2 / 2 / 3 / 3;place-self:safe center safe end").value();
  for (bool vertical : {false, true}) {
    auto spec = tracks;
    if (vertical) spec.writing_mode = GridWritingMode::vertical_rl;
    auto g = div().grid_template(spec).size(30, 25).padding({2, 1, 2, 1}).border_1()
        .child(div().absolute().size(21, 21).grid_placement(place))
        .child(div().absolute().size(33, 35).grid_placement(place))
        .child(div().absolute().size(3, 3).left(0).top(0)).build();
    const auto state = grid_test::grid_node(g).layout_grid({});
    if (state.box.size.width != 34 || state.box.size.height != 31 ||
        state.content.origin.x != 2 || state.content.origin.y != 3)
      throw std::runtime_error("grid border and padding must be separate");
    if (vertical) grid_test::expect(g, 0, {{11.5F, 4}, {21, 21}});
    else grid_test::expect(g, 0, {{3, 2.5F}, {21, 21}});
    grid_test::expect(g, 1, {{vertical ? 0.f : 1.f, 1}, {33, 35}});
    grid_test::expect(g, 2, {{1, 1}, {3, 3}});
  }
  auto item = div().css_grid().size(10, 8).p(3).border_1().child(div()).build();
  const auto scroll = grid_test::grid_node(item).layout_grid({}).scroll_size;
  if (scroll.width != 16 || scroll.height != 14)
    throw std::runtime_error("scroll extent included the border");
  auto g = div().css_grid().child(std::move(item)).build();
  (void)g->layout({});
  grid_test::expect(g, 0, {{0, 0}, {18, 16}});
}

void area_limits() {
  GridElement grid(parse_grid_template("grid:50px / 100px").value());
  auto& item = grid.children().emplace_back(div().build());
  const auto css = "min-width:130%;min-height:calc(40% + 5px);max-height:10%";
  auto p = parse_grid_placement(css).value();
  item->set_grid_placement(parse_grid_placement(serialize_grid_css(p)).value());
  const auto check = [&](float width, float height) {
    (void)grid.layout({});
    const auto s = item->layout_bounds().value().size;
    if (s.width != width || s.height != height)
      throw std::runtime_error("area percentage limits: " + std::to_string(s.width) + ", " +
                               std::to_string(s.height));
  };
  check(130, 25);
  grid.set_grid_template(parse_grid_template("grid:100px / 200px").value());
  check(260, 45);
  item->set_grid_placement(parse_grid_placement("max-width:40%;max-height:0%").value());
  check(80, 0);
  item->set_grid_placement({});
  check(200, 100);
}

// abspos/positioned-grid-items-022.html. Neither the content alignment nor
// outlying line references may move the sole line or create an implicit track.
void empty_lines() {
  const auto positioned = [](std::string_view css) {
    return div().absolute().inset({}).w_pct(100).h_pct(100)
        .grid_placement(parse_grid_placement(css).value());
  };
  for (bool reverse : {false, true}) {
    auto spec = parse_grid_template("place-content:center end").value();
    if (reverse) {
      spec.writing_mode = GridWritingMode::vertical_rl;
      spec.rtl = true;
    }
    auto grid = div().grid_template(spec).size(100, 100).p(5)
        .child(positioned("grid-area:1/1/auto/auto"))
        .child(positioned("grid-area:auto/auto/1/1"))
        .child(positioned("grid-area:-1/-1"))
        .child(positioned("grid-area:2/2"))
        .child(positioned("grid-area:auto/auto/-2/-2"))
        .child(positioned("grid-area:missing")).build();
    const auto state = grid_test::grid_node(grid).layout_grid({});
    if (!state.columns.sizes.empty() || !state.rows.sizes.empty())
      throw std::runtime_error("absolute child created tracks in empty grid");
    const float start = reverse ? 0.f : 5.f;
    const float end = reverse ? 105.f : 0.f;
    grid_test::expect(grid, 0, {{start, start}, {105, 105}});
    grid_test::expect(grid, 1, {{end, end}, {5, 5}});
    grid_test::expect(grid, 2, {{start, start}, {105, 105}});
    for (int i = 3; i < 6; ++i)
      grid_test::expect(grid, i, {{0, 0}, {110, 110}});
  }
}

void fit_narrow_area() {
  struct Word final : StyledElement, GridIntrinsicMeasurement {
    Word() : StyledElement(Style{}) {
      set_position(Position::absolute);
      set_grid_placement({.column = {.end = 1}, .row = {.end = 1}});
      set_inset({.right = 10, .bottom = 35});
    }
    float grid_min_content_width(DpiScale) const override { return 50; }
    LayoutOutput layout(LayoutInput input) const override {
      const Size size = constrain_size({50, 25}, input.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
  };
  auto g = div().css_grid().size(100, 100).pl(5).pt(20).grid_cols(1).grid_rows(1)
      .child(std::make_unique<Word>()).build();
  (void)g->layout({});
  grid_test::expect(g, 0, {{-55, -40}, {50, 25}});
}

void coincident_lines() {
  const auto placed = [](std::string_view css) {
    return div().absolute().left(0).top(0).w_pct(100).h_pct(100)
        .grid_placement(parse_grid_placement(css).value());
  };
  auto box = div().grid_template(parse_grid_template(
      "grid: 50px 30px / 40px 20px;gap:5px").value())
      .child(placed("grid-area:1/1/1/1"))
      .child(placed("grid-area:1/1/auto/auto"))
      .child(placed("grid-area:1/1/-3/-3"))
      .child(placed("grid-area:-4/-4/-4/-4")).build();
  (void)box->layout({});
  grid_test::expect(box, 0, {{0, 0}, {40, 50}});
  grid_test::expect(box, 1, {{0, 0}, {65, 85}});
  grid_test::expect(box, 2, {{0, 0}, {40, 50}});
  grid_test::expect(box, 3, {{0, 0}, {65, 85}});
}
} // namespace

int main() {
  try {
    grid_containing_block();
    anchored_shrink_to_fit();
    overflow_alignment();
    safe_grid_area();
    empty_lines();
    area_limits();
    fit_narrow_area();
    coincident_lines();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
