#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridTemplate lanes(std::string_view style) {
  return parse_grid_template(std::string("display:grid-lanes;fit-tolerance:0px;") + std::string(style),
                             {.profile=GridCssProfile::lanes}).value();
}

void packed(bool rows) {
  auto t = lanes(rows ? "grid-template-rows:30px 50px;gap:4px" : "grid-template-columns:30px 50px;gap:4px");
  auto root = grid().grid_template(t)
      .child(rows ? div().w(65) : div().h(65))
      .child(rows ? div().w(15) : div().h(15))
      .child(rows ? div().w(21) : div().h(21)).build();
  for (bool capture : {true, false}) {
    const auto out = capture ? grid_test::grid_node(root).layout_grid({}).box : root->layout({});
    grid_test::expect(root, 2, rows ? Rect{{19,34},{21,50}} : Rect{{34,19},{50,21}});
    if ((rows ? out.size.width : out.size.height) != 65)
      throw std::runtime_error("independent Grid Lanes uses an ordinary grid row");
  }
}

void repeated() {
  auto t = lanes("grid-template-columns:repeat(auto-fill, max-content);gap:5px");
  auto root = grid().grid_template(t).w(130)
      .child(div().size(20, 10)).child(div().size(40, 60)).child(div().size(25, 20)).build();
  const auto frame = grid_test::grid_node(root).layout_grid({});
  if (frame.columns.sizes != std::vector<float>{40, 40, 40})
    throw std::runtime_error("lost hypothetical lane widths: " + frame.columns.resolved_css());
  grid_test::expect(root, 2, {{90,0},{25,20}});
}

void subgrid(bool automatic) {
  auto t = lanes("grid-template-columns:[a] 20px [b] 50px [c] 30px");
  const auto shared = parse_grid_template("display:grid;grid-template-columns:subgrid").value();
  auto root = grid().grid_template(t)
      .child(grid().grid_template(shared)
          .grid_placement(parse_grid_placement(automatic ? "grid-column:span 3" : "grid-column:a/-1").value())
          .child(div().h(14).grid_placement(parse_grid_placement("grid-column:b").value())))
      .build();
  const auto frame = grid_test::grid_node(root).layout_grid({});
  const auto& child = grid_test::grid_node(root).children().front();
  grid_test::expect(child, 0, automatic ? Rect{{70,0},{30,14}} : Rect{{20,0},{50,14}});
  if (frame.subgrids.at(0).columns.sizes != frame.columns.sizes)
    throw std::runtime_error("lane subgrid snapshot has different tracks");
}

void intrinsic() {
  auto t = lanes("grid-template-columns:repeat(3,max-content)");
  auto root = grid().grid_template(t).child(div().size(51,15)).child(div().size(20,24)).build();
  const auto frame = grid_test::grid_node(root).layout_grid({});
  if (frame.columns.sizes != std::vector<float>{51,51,51} || frame.box.size.width != 153)
    throw std::runtime_error("automatic item did not size every possible lane");
}

// In a column lane an orthogonal row subgrid contributes a *block*
// size. Its standalone columns need their own inline constraint before
// measuring the number of wrapped lines, not the parent column breadth.
class WrappedRun final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  explicit WrappedRun(Style s) : StyledElement(s) {}
  float grid_min_content_width(DpiScale) const override { return 12; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return 24; }
  LayoutOutput layout(LayoutInput input) const override {
    const bool wraps = input.constraints.max_size.height < 48;
    const auto size = constrain_size({wraps ? 24.F : 12.F, 48}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void orthogonal_standalone() {
  const auto host = lanes("grid-template-columns:auto;place-content:start");
  for (const auto mode : {"vertical-lr", "vertical-rl"}) {
    auto child = grid().grid_template(parse_grid_template(
        std::string("grid-template-rows:subgrid;writing-mode:") + mode).value())
        .child(std::make_unique<WrappedRun>(Style{})).build();
    auto& nested = dynamic_cast<GridElement&>(*child);
    auto root = grid().grid_template(host).child(std::move(child)).build();
    for (int h : {0, 60, 0}) {
      if (h) nested.set_inline_style({.preferred_size=Size{0, 60}});
      else nested.set_inline_style({});
      const auto out = grid_test::grid_node(root).layout_grid({});
      const Size size = h ? Size{12, 60} : Size{24, 24};
      if (out.subgrids.size() != 1 || !out.subgrids[0].rows.subgrid)
        throw std::runtime_error("orthogonal lane axis not inherited");
      grid_test::expect(root, 0, {{}, size});
      grid_test::expect(grid_test::grid_node(root).children()[0], 0, {{}, size});
    }
  }
}

void static_position() {
  auto t = lanes("grid-template-columns:20px [outer] 30px 40px");
  auto root = grid().grid_template(t).child(
      grid().grid_template(parse_grid_template("grid-template-columns:subgrid [outer]").value())
          .h(20).col_span_full().child(div().size(8,9))).build();
  auto& host = dynamic_cast<GridElement&>(*grid_test::grid_node(root).children().front());
  host.set_static_grid_item(true);
  auto& item = host.children().front();
  item->set_position(Position::absolute);
  item->set_grid_placement(parse_grid_placement("grid-column:outer;left:0;top:0").value());
  (void)root->layout({});
  if (item->layout_bounds().value().origin.x != 20)
    throw std::runtime_error("static subgrid supplied the wrong lane containing block");
  host.set_static_grid_item(false);
  (void)root->layout({});
  if (item->layout_bounds().value().origin.x != 0)
    throw std::runtime_error("local lane containing block did not update");
}
} // namespace

int main() {
  try {
    packed(false);
    packed(true);
    repeated();
    subgrid(false);
    subgrid(true);
    intrinsic();
    orthogonal_standalone();
    static_position();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
