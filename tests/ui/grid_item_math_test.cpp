#include "grid_test_support.hpp"
#include "cgpui/ui/grid_container_box.hpp"
#include "cgpui/ui/grid_lane_image.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridPlacement parse(std::string_view css) {
  auto result = parse_grid_placement(css);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void sizes() {
  const auto css = "width:min(75%, 12em);height:clamp(10px, 50%, 70px);"
                   "min-width:max(60px, 20%);max-height:min(8em, 40%)";
  if (grid_css_value(css, "width").value() != "min(75%, 12em)" ||
      grid_css_value(css, "width", {}, true).value() != "min(75%, 192px)")
    throw std::runtime_error("nonlinear item width serialization");
  const auto p = parse(serialize_grid_css(parse(grid_css_text(css).value())));
  const GridItemLimit typed{.pixels=100, .calculation=p.limits.width.value().calculation};
  if (!typed.has_percentage() || typed.resolve(80) != 60 || typed.resolve(400) != 192)
    throw std::runtime_error("typed calculation must replace both linear terms");
  auto root = div().css_grid().child(div().grid_placement(p)).build();
  auto& grid = dynamic_cast<GridElement&>(*root);
  const auto check = [&](float w, float h, Size expected) {
    auto tracks = GridTemplate::css();
    tracks.columns = {GridTrack::px(w)};
    tracks.rows = {GridTrack::px(h)};
    grid.set_grid_template(std::move(tracks));
    (void)grid.layout_grid({});
    grid_test::expect(root, 0, {{0, 0}, expected});
  };
  check(200, 100, {150, 40});
  check(400, 200, {192, 70});
  check(40, 20, {60, 8});
  check(200, 100, {150, 40});
}

void edges() {
  const auto css = "padding:min(20%, 15px) max(2px, 5%);margin-inline-start:min(10% - 12px, 6px)";
  const auto edges = parse(serialize_grid_css(parse(css)));
  for (const auto mode : {GridWritingMode::horizontal_tb, GridWritingMode::vertical_lr}) {
    const auto box = grid_container_edges({}, edges, {200, 50}, mode).value();
    const bool horizontal = mode == GridWritingMode::horizontal_tb;
    if (box.padding.top != (horizontal ? 15 : 10) || box.padding.left != (horizontal ? 10 : 2.5F) ||
        box.margin.left != (horizontal ? 6 : -7))
      throw std::runtime_error("margin/padding must use the containing inline size");
  }
  const auto inset = parse(serialize_grid_css(parse("inset:min(30%, 40px) auto auto max(25%, 20px)")));
  auto grid = div().css_grid().grid_cols({GridTrack::px(200)}).grid_rows({GridTrack::px(100)})
      .child(div().grid_placement(inset)).build();
  (void)grid->layout({});
  grid_test::expect(grid, 0, {{50, 30}, {200, 100}});

  const auto negative = parse("padding:calc(min(10%, 5px) - 20px);margin:calc(min(10%, 5px) - 20px)");
  const auto box = grid_container_edges({}, negative, {200, 100}, GridWritingMode::horizontal_tb).value();
  if (box.padding.left != 0 || box.margin.left != -15)
    throw std::runtime_error("signed margin and nonnegative padding range clamping");
}

void cyclic() {
  // An indefinite percentage in a minimum uses zero as its basis.
  // The same percentage in a preferred or maximum size is auto/none.
  auto grid = div().css_grid().size(30, 30).child(div().child(div().size(100, 100))).build();
  const auto check = [&](std::string_view css, float track, float used) {
    const auto& root = grid_test::grid_node(grid);
    root.children().front()->set_grid_placement(parse(css));
    if (root.layout_grid({}).columns.sizes.at(0) != track)
      throw std::runtime_error(std::string("cyclic item contribution: ") + std::string(css));
    grid_test::expect(grid, 0, {{0, 0}, {used, 100}});
  };
  check("min-width:clamp(40px, 150%, 80px)", 40, 60);
  check("max-width:min(50%, 90px)", 100, 50);
  check("width:max(25%, 40px)", 100, 40);

  const ImageAssetDescriptor asset{.id=ImageAssetId{2}, .logical_size={100, 50}};
  auto photo = image(asset).build();
  photo->set_grid_placement(parse("width:max(20px, 150%);max-width:max(25px, 75%)"));
  auto box = div().css_grid().grid_cols({GridTrack::min_content()}).child(std::move(photo)).build();
  if (grid_test::grid_node(box).layout_grid({}).columns.sizes.at(0) != 20)
    throw std::runtime_error("compressible image minimum");
  grid_test::expect(box, 0, {{0, 0}, {25, 12.5F}});
}

void lanes() {
  const auto grid = parse_grid_template("grid-template-columns:160px").value();
  const GridLaneBox boxes[]{{parse("width:min(30px, 50%);height:max(30px, 50%)"), {10, 10}, {20, 20}}};
  const auto layout = layout_grid_lane_boxes(grid, boxes, {.available=160, .stacking_extent=100}).value();
  if (layout.sizes[0].width != 30 || layout.sizes[0].height != 50)
    throw std::runtime_error("lane dimensions");
  const GridLaneImage photos[]{{parse("width:min(60px, 50%)"), {.logical_size={20, 10}}}};
  const auto images = layout_grid_lane_images(grid, photos, {.available=160}).value();
  if (images.sizes[0].width != 60 || images.sizes[0].height != 30)
    throw std::runtime_error("lane image ratio transfer");
}

} // namespace

int main() {
  try {
    sizes();
    edges();
    cyclic();
    lanes();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
