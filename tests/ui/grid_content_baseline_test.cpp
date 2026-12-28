#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

class Line final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Line(float h, std::string_view css) : StyledElement(Style{}), line_(h) {
    set_grid_placement(parse_grid_placement(css).value());
  }
  float grid_min_content_width(DpiScale) const override { return 10; }
  std::optional<float> grid_baseline(Size, DpiScale, bool, bool width) const override {
    if (width) return {};
    return style().margin.top + style().padding.top + line_ * .8F;
  }
  LayoutOutput layout(LayoutInput input) const override {
    const auto& p = style().padding;
    const auto& m = style().margin;
    const auto size = constrain_size({10, line_ + p.top + p.bottom + m.top + m.bottom}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
 private:
  float line_;
};

void parse() {
  using B = GridContentBaseline;
  auto item = parse_grid_placement("align-content:first baseline!important;align-content:last baseline").value();
  if (item.content_baseline != B::first ||
      parse_grid_placement(serialize_grid_css(item)).value().content_baseline != B::first ||
      parse_grid_placement("align-content:last baseline;align-content:initial").value().content_baseline != B::none ||
      parse_grid_placement("align-content:last") || parse_grid_placement("align-content:safe baseline"))
    throw std::runtime_error("content baseline declaration");
}

void mixed() {
  GridElement grid(parse_grid_template("grid: auto / 10px 10px").value());
  grid.children().push_back(std::make_unique<Line>(30, "align-self:baseline"));
  grid.children().push_back(std::make_unique<Line>(10, "align-self:self-start;align-content:baseline"));
  auto& item = dynamic_cast<Line&>(*grid.children().back());
  for (std::string size : {"", "", "height:10px;align-self:stretch", "height:10px;align-self:normal"}) {
    if (!size.empty()) item.set_grid_placement(parse_grid_placement("align-content:baseline;" + size).value());
    const auto state = grid.layout_grid({});
    if (state.rows.sizes.at(0) != 30 || item.style().padding.top != 16 || item.style_state().base.padding.top ||
        item.layout_bounds()->origin.y != 0 || item.layout_bounds()->size.height != 26 || grid.block_baseline() != 24)
      throw std::runtime_error("first baseline moved the border instead of expanding used padding");
  }
  item.set_grid_placement(parse_grid_placement("align-content:baseline;align-self:center").value());
  (void)grid.layout_grid({});
  if (item.style().padding.top || item.layout_bounds()->origin.y != 10)
    throw std::runtime_error("uncoordinated baseline or stale used padding");
  grid.children().front()->set_grid_placement(parse_grid_placement("align-self:last baseline").value());
  item.set_grid_placement(parse_grid_placement("align-content:last baseline;align-self:self-end").value());
  (void)grid.layout_grid({});
  if (item.style().padding.bottom != 4 || item.layout_bounds()->origin.y != 16 ||
      item.layout_bounds()->size.height != 14)
    throw std::runtime_error("last baseline did not expand end padding");
}

void exported_priority() {
  GridElement row(parse_grid_template("grid:60px / 10px 10px").value());
  row.children().push_back(std::make_unique<Line>(10, "align-self:last baseline"));
  row.children().push_back(std::make_unique<Line>(30, "align-self:self-start;align-content:baseline"));
  (void)row.layout_grid({});
  if (row.block_baseline() != 24 || row.block_baseline(true) != 58)
    throw std::runtime_error("mixed first/last preferences lost to grid order");

  auto tracks = parse_grid_template("grid:60px / repeat(3,10px)").value();
  GridElement natural(tracks);
  natural.children().push_back(div().h(45).build());
  natural.children().push_back(std::make_unique<Line>(20, "align-self:center"));
  natural.children().push_back(div().h(60).build());
  (void)natural.layout_grid({});
  if (natural.block_baseline() != 45 || natural.block_baseline(true) != 60)
    throw std::runtime_error("Grid 2 §11.6 skipped an edge item with a synthesized baseline");
  tracks.baseline_fallback = GridBaselineFallback::prefer_natural;
  natural.set_grid_template(std::move(tracks));
  (void)natural.layout_grid({});
  if (natural.block_baseline() != 36 || natural.block_baseline(true) != 36)
    throw std::runtime_error("synthesis took precedence over a natural baseline");
}

void orthogonal_export() {
  for (const auto* mode : {"vertical-lr", "vertical-rl"}) {
    auto g = grid().grid_template(parse_grid_template(
        std::string("display:inline-grid;grid-auto-flow:column;text-orientation:sideways;writing-mode:")+mode).value())
        .child(div().size(150, 100))
        .child(div().size(75, 50).grid_placement(parse_grid_placement(
            "writing-mode:horizontal-tb;align-self:baseline").value()))
        .child(div().size(100, 75)).build();
    (void)g->layout({});
    grid_test::expect(g, 1, {{0, 100}, {75, 50}});
    if (grid_test::grid_node(g).block_baseline() != 0)
      throw std::runtime_error("wrong orthogonal container baseline");
  }
}

} // namespace

int main() {
  try {
    parse();
    mixed();
    exported_priority();
    orthogonal_export();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
