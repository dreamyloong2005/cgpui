#include "grid_test_support.hpp"
#include "cgpui/ui/grid_container_box.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;
using grid_test::grid_node;

GridPlacement placement(std::string_view css) {
  auto p = parse_grid_placement(css);
  if (!p) throw std::runtime_error(p.error().message);
  return std::move(*p);
}

void containing_inline_size() {
  auto p = placement("padding-top:10%;padding-left:calc(10% + 1px);margin-bottom:-5%");
  Style original;
  original.padding.right = 7;
  for (auto mode : {GridWritingMode::horizontal_tb, GridWritingMode::vertical_lr, GridWritingMode::vertical_rl}) {
    const auto box = grid_container_edges(original, p, {400, 300}, mode).value();
    const auto x = mode == GridWritingMode::horizontal_tb ? 40 : 30;
    if (box.padding.top != x || box.padding.left != x + 1 || box.padding.right != 7 ||
        box.margin.bottom != -x / 2 || original.padding.top != 0)
      throw std::runtime_error("Grid container edges used the wrong percentage basis");
  }
  if (grid_container_edges(original, p, {400, -1}, GridWritingMode::vertical_rl))
    throw std::runtime_error("negative containing inline size");
}

void declarations() {
  auto css = "width:calc(50% + 2em)!important; width:0; height:calc(0% - 5px)";
  const auto p = placement(css);
  const auto sizes = placement(serialize_grid_css(p)).limits;
  if (!sizes.width || sizes.width->percent != 50 || sizes.width->pixels != 32 ||
      !sizes.height || sizes.height->percent != 0 || sizes.height->pixels != -5 ||
      grid_css_value(css, "width", {}, true).value() != "calc(50% + 32px)" ||
      grid_css_value("width:0;height:auto", "width").value() != "0px" ||
      grid_css_value("height:initial", "height", {}, true).value() != "auto" ||
      placement("width:1em;width:auto").limits.width ||
      placement("height:2%;height:unset").limits.height)
    throw std::runtime_error("item size cascade or CSSOM round trip");
  for (auto invalid : {"width:-1px", "height:1fr", "height:none", "width:calc(1 + 2%)"}) {
    if (parse_grid_placement(invalid)) throw std::runtime_error("invalid preferred size");
  }
}

// grid-definition/grid-minimum-contribution-with-percentages.html:
// a cyclic preferred size does not replace the intrinsic contribution.
// Once the tracks are fitted, resolve all three dimensions on each axis.
void minimum_contribution() {
  auto grid = div().css_grid().size(50, 50)
      .child(div().child(div().size(100, 100))).build();
  const auto& root = grid_node(grid);
  const std::string min = "min-width:calc(100% + 50px);min-height:calc(100% + 50px);";
  const std::string max = "max-width:calc(100% - 50px);max-height:calc(100% - 50px);";
  const std::string size = "width:calc(100% + 10px);height:calc(100% + 10px);";
  const auto stage = [&](std::string_view css, std::string_view track, float used) {
    root.children().front()->set_grid_placement(placement(css));
    const auto layout = root.layout_grid({});
    if (layout.columns.resolved_css() != track || layout.rows.resolved_css() != track)
      throw std::runtime_error(std::string(css) + " got " + layout.columns.resolved_css() +
                               " / " + layout.rows.resolved_css());
    expect(grid, 0, {{0, 0}, {used, used}});
  };
  stage("", "100px", 100);
  stage(min, "50px", 100);
  stage(max, "100px", 50);
  stage(size, "100px", 110);
  stage(min + max, "50px", 100);
  stage(min + size, "50px", 100);
  stage(max + size, "100px", 50);
  stage(min + max + size, "50px", 100);
  stage("width:calc(0% + 7px);height:calc(0% + 7px)", "100px", 7);
  stage("width:7px;height:7px", "50px", 7);
  stage("width:0;height:0", "50px", 0);
  stage("", "100px", 100);
}

void definite_area() {
  auto box = div().css_grid().grid_cols({GridTrack::px(140)}).grid_rows({GridTrack::px(80)})
      .child(div().grid_placement(placement("padding:2px;margin:3px;place-self:end;"
           "width:calc(50% + 5px);height:calc(50% - 45px);max-width:calc(50% - 2px)")))
      .child(div().absolute().left(20).top(10).grid_placement(
          placement("width:calc(50% + 5px);height:calc(50% - 5px)"))).build();
  (void)box->layout({});
  expect(box, 0, {{62, 70}, {78, 10}});
  expect(box, 1, {{20, 10}, {75, 35}});
}

void inset_percentages() {
  const auto css = "inset: -10% auto 1em calc(25% - 4px); bottom: initial";
  const auto p = placement(serialize_grid_css(placement(css)));
  if (p.inset.bottom || !p.inset.top || p.inset.top->percent != -10 ||
      grid_css_value(css, "inset", {}, true).value() != "-10% auto auto calc(25% - 4px)" ||
      grid_css_text("inset:1px 2px 1px 2px").value() != "inset: 1px 2px;" ||
      parse_grid_placement("inset:10% 1fr") || parse_grid_placement("inset:auto auto auto 0 0"))
    throw std::runtime_error("inset CSS round trip");
  auto box = div().css_grid().grid_cols({GridTrack::px(200), GridTrack::px(120)})
      .grid_rows({GridTrack::px(60)}).child(div().grid_placement(p))
      .child(div().absolute().grid_placement(placement(
          "grid-column:2/3;grid-row:1/2;inset:10% 25% 0"))).build();
  (void)box->layout({});
  expect(box, 0, {{46, -6}, {200, 60}});
  expect(box, 1, {{230, 6}, {60, 54}});
  auto& first = *grid_node(box).children().front();
  first.set_grid_placement(placement("grid-column:2;inset:0 25% 20% auto"));
  (void)box->layout({});
  expect(box, 0, {{170, 0}, {120, 60}});
}

void intrinsic_sizes() {
  const auto p = placement(serialize_grid_css(placement(
      "width:10px;width:fit-content;height:stretch;min-width:max-content;min-width:min-content")));
  if (p.limits.width || p.limits.width_keyword != GridItemSizing::fit_content ||
      p.limits.height_keyword != GridItemSizing::stretch ||
      !p.limits.min_width_min_content || p.min_width_max_content ||
      grid_css_value("width:fit-content", "width", {}, true).value() != "fit-content" ||
      placement("min-width:min-content;min-width:5px").limits.min_width_min_content ||
      placement("height:stretch;height:unset").limits.height_keyword != GridItemSizing::automatic)
    throw std::runtime_error("intrinsic size cascade");

  auto box = div().css_grid().grid_template(*parse_grid_template(
      "grid-template-columns:minmax(auto,50px)"))
      .child(div().child(div().size(100, 25))).build();
  const auto& root = grid_node(box);
  const auto stage = [&](std::string_view css, float track) {
    root.children().front()->set_grid_placement(placement(css));
    const auto result = root.layout_grid({});
    if (result.columns.sizes.front() != track)
      throw std::runtime_error(std::string(css) + " got " + result.columns.resolved_css());
    expect(box, 0, {{0, 0}, {track, 25}});
  };
  stage("width:stretch;justify-self:start", 50);
  stage("width:fit-content", 100);
  stage("width:min-content", 100);
  stage("width:max-content", 100);
  stage("min-width:min-content", 100);
  stage("width:auto", 50);
}

void intrinsic_maxima() {
  auto box = div().css_grid().grid_cols({GridTrack::px(200)}).grid_rows({GridTrack::px(150)})
      .child(div().child(div().size(50, 30))).build();
  const auto stage = [&](std::string_view css, Size used) {
    auto& item = *grid_node(box).children().front();
    item.set_grid_placement(placement(serialize_grid_css(placement(css))));
    (void)box->layout({});
    expect(box, 0, {{0, 0}, used});
  };
  stage("max-width:max-content;max-height:min-content;padding:10px 20px", {90, 50});
  stage("width:180px;height:100px;max-width:max-content;max-height:fit-content", {50, 30});
  stage("max-width:min-content;min-width:90px;max-height:max-content;min-height:75px", {90, 75});
  stage("max-width:max-content;max-width:15px;max-height:min-content;max-height:none", {15, 150});
  stage("max-width:20px;max-width:max-content;max-height:10px;max-height:max-content", {50, 30});
  stage("max-width:max-content;max-width:unset", {200, 150});
  if (grid_css_value("max-width:max-content", "max-width", {}, true).value() != "max-content" ||
      parse_grid_placement("max-height:auto"))
    throw std::runtime_error("intrinsic maximum CSSOM");
}

class VerticalRun final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  VerticalRun() : StyledElement(Style{}) {}
  float grid_min_content_width(DpiScale) const override { return 16; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return 30; }
  LayoutOutput layout(LayoutInput input) const override {
    const auto width = input.constraints.max_size.height < 70 ? 32.F : 16.F;
    const auto size = constrain_size({width, 70}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void vertical_keywords() {
  for (const auto* display : {"display:grid", "display:grid-lanes"}) {
    const auto css = std::string(display) + ";grid-template-columns:80px";
    GridElement root(parse_grid_template(css, {.profile=GridCssProfile::lanes}).value());
    root.children().push_back(std::make_unique<VerticalRun>());
    const auto stage = [&](std::string sizes, float width, float height) {
      auto& item = *root.children().front();
      item.set_grid_placement(placement("writing-mode:vertical-rl;justify-self:start;" + sizes));
      (void)root.layout_grid({});
      const auto actual = item.layout_bounds()->size;
      if (actual.width != width || actual.height != height)
        throw std::runtime_error(css + ": block keyword ignored vertical line breaks for " + sizes);
    };
    stage("width:min-content;height:min-content", 32, 30);
    stage("width:min-content;height:max-content", 16, 70);
    stage("width:60px;max-width:min-content;height:min-content", 32, 30);
  }
}

void signed_intrinsic_size() {
  auto root = div().css_grid().size(30, 20)
      .child(div().bg(rgb(30, 40, 50)).child(div().size(15, 10))).build();
  auto& child = *grid_node(root).children().front();
  for (const char* keyword : {"min-content", "max-content", "fit-content"}) {
    child.set_grid_placement(placement(std::string("height:") + keyword + ";margin-top:-16px"));
    (void)root->layout({});
    expect(root, 0, {{0, 0}, {30, 0}});
    PaintList paint;
    root->paint(paint);
    if (paint.commands().size() != 1 || paint.commands()[0].solid_rect.rect.size.height != 10 ||
        paint.commands()[0].solid_rect.rect.origin.y != -16)
      throw std::runtime_error("signed intrinsic outer height changed the painted size");
  }
}

void failed_measurement() {
  struct Throwing final : StyledElement {
    Throwing() : StyledElement(Style{}.with_preferred_size({7, 4})) {}
    LayoutOutput layout(LayoutInput input) const override {
      if (!style().preferred_size.height) throw std::runtime_error("height probe");
      return StyledElement::layout(input);
    }
  };
  auto item = std::make_unique<Throwing>();
  auto* target = item.get();
  item->set_grid_placement(placement("min-width:max-content;min-height:min-content"));
  auto root = div().css_grid().child(std::move(item)).build();
  try {
    (void)root->layout({});
    throw std::runtime_error("did not measure height");
  } catch (const std::runtime_error& error) {
    if (std::string_view(error.what()) != "height probe") throw;
  }
  if (target->style().preferred_size.height != 4 || target->style().min_size.width != 0)
    throw std::runtime_error("failed probe leaked its working style");
}

void zero_area_image() {
  // grid-items/grid-item-minmax-img-001.html: the automatic minimum
  // is capped at zero, but the image still overflows at its natural size.
  const ImageAssetDescriptor asset{.id = ImageAssetId{2}, .logical_size = {100, 100}};
  auto root = div().grid_template(*parse_grid_template(
      "display:inline-grid;grid-template-columns:minmax(auto,0);grid-template-rows:minmax(auto,0)"))
      .w(200).child(image(asset).build())
      .child(div().grid_placement(placement("aspect-ratio:1"))).build();
  const auto& grid = grid_node(root);
  const auto layout = grid.layout_grid({});
  if (layout.columns.resolved_css() != "0px" || layout.rows.resolved_css() != "0px 0px")
    throw std::runtime_error("natural image size expanded a capped track");
  expect(root, 0, {{0, 0}, {100, 100}});
  expect(root, 1, {{0, 0}, {0, 0}});
  for (auto css : {"justify-self:stretch", "align-self:stretch", "width:100%", "height:0"}) {
    grid.children().front()->set_grid_placement(placement(css));
    (void)root->layout({});
    expect(root, 0, {{0, 0}, {0, 0}});
  }
  grid.children().front()->set_grid_placement(placement("height:30px"));
  (void)root->layout({});
  expect(root, 0, {{0, 0}, {30, 30}});
}

void cyclic_image_contributions() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{2}, .logical_size = {100, 100}};
  for (bool width : {false, true}) {
    const std::string axis = width ? "width:" : "height:";
    const auto check = [&](std::string css, float min, float max) {
      for (bool minimum : {false, true}) {
        auto photo = image(asset).build();
        photo->set_grid_placement(placement(css));
        const auto track = minimum ? GridTrack::min_content() : GridTrack::max_content();
        auto root = div().css_grid().grid_cols({width ? track : GridTrack::px(200)})
            .grid_rows({width ? GridTrack::px(200) : track}).child(std::move(photo)).build();
        const auto layout = grid_node(root).layout_grid({});
        const auto& tracks = width ? layout.columns : layout.rows;
        if (tracks.sizes.at(0) != (minimum ? min : max))
          throw std::runtime_error("cyclic image contribution for " + css + ": " + tracks.resolved_css());
      }
    };
    // CSS Sizing §5.2.1 applies to both axes; the proposed inline-only
    // exception in CSSWG #12133 has not been adopted.
    check(axis + "100%", 0, 100);
    check("max-" + axis + "50%", 0, 100);
    // §2.2: raise max-content to min-content, not the reverse. A cyclic
    // maximum by itself is a cap and must not make the image grow.
    const auto preferred = axis + "calc(75% + 180px)";
    check(preferred, 180, 180);
    check(preferred + ";max-" + axis + "160px", 160, 160);
    check(preferred + ";max-" + axis + "calc(75% + 130px)", 130, 130);
    check("max-" + preferred, 100, 100);
  }
}

void ratio_text_contributions() {
  struct Words final : StyledElement, GridIntrinsicMeasurement {
    explicit Words(float word) : StyledElement(Style{}), minimum(word) {}
    float grid_min_content_width(DpiScale) const override { return minimum; }
    LayoutOutput layout(LayoutInput in) const override {
      const auto size = constrain_size({90, 20}, in.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
    float minimum;
  };
  for (auto track : {GridTrack::min_content(), GridTrack::max_content()}) {
    const auto check = [&](float word, const char* css, bool scrollable, float expected) {
      auto item = std::make_unique<Words>(word);
      auto p = placement(std::string{"height:20px;aspect-ratio:1;"} + css);
      p.scrollable_x = scrollable;
      item->set_grid_placement(std::move(p));
      auto grid = div().css_grid().grid_cols({track}).child(std::move(item)).build();
      const auto layout = grid_node(grid).layout_grid({});
      if (layout.columns.sizes.at(0) != expected)
        throw std::runtime_error("wrong ratio contribution: " + layout.columns.resolved_css());
      expect(grid, 0, {{0, 0}, {expected, 20}});
    };
    check(18, "", false, 20);
    check(40, "", false, 40);
    check(40, "justify-self:start;max-width:30px", false, 30);
    check(40, "min-width:0", false, 20);
    check(40, "", true, 20);
    check(40, "width:15px", false, 15);
  }
}

void ratio_transfer_limits() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{2}, .logical_size = {100, 50}};
  auto root = div().grid_template(*parse_grid_template("inline-size:min-content"))
      .child(image(asset).build()).build();
  const auto& grid = grid_node(root);
  const auto check = [&](std::string_view css, float w, float h) {
    grid.children().front()->set_grid_placement(placement(css));
    const auto result = grid.layout_grid({});
    if (result.box.size.width != w || result.box.size.height != h)
      throw std::runtime_error("ratio transferred back to a definite axis: " + std::string(css));
    expect(root, 0, {{0, 0}, {w, h}});
  };
  check("height:25px;max-width:40px", 40, 25);
  check("width:120px;max-height:25px", 120, 25);
  check("width:25px;min-height:100px", 25, 100);
  check("width:120px;max-width:40px", 40, 20);
  check("max-height:30px", 60, 30);
}

// A min-height probe may return exactly the eventual stretched size.
// Reusing its descendants would incorrectly treat all percentages as 100%.
void descendant_percentage() {
  for (float percent : {0.0F, 25.0F, 50.0F, 100.0F}) {
    auto box = div().css_grid().grid_cols({GridTrack::px(100), GridTrack::px(100)})
        .child(div().min_h(100).child(div().w_pct(100).h_pct(percent)))
        .child(div().h(100)).build();
    auto& grid = grid_node(box);
    const auto& item = dynamic_cast<const StyledElement&>(*grid.children().front());
    for (float height : {100.0F, 180.0F, 100.0F}) {
      grid.children().back()->set_grid_placement(placement("height:" + std::to_string(height) + "px"));
      (void)grid.layout_grid({});
      const auto size = item.child()->layout_bounds().value().size;
      if (size.width != 100 || size.height != height * percent / 100)
        throw std::runtime_error("intrinsic min-height probe reused for percentage descendant");
    }
  }
}

void descendant_image() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{2}, .logical_size = {18, 6}};
  const auto photo = [&] {
    return image(asset).style(Style{}.with_percentage_size({.height = 50})).build();
  };
  const auto check = [](const Element& item, float width, float height) {
    const auto box = dynamic_cast<const StyledElement&>(item).child()->layout_bounds();
    if (!box || box->size.width != width || box->size.height != height)
      throw std::runtime_error("wrong image size inside percentage-dependent item");
  };
  for (const auto* css : {"inline-size:min-content", "inline-size:max-content",
                          "inline-size:fit-content", "display:inline-grid"}) {
    auto root = div().grid_template(*parse_grid_template(css)).h(140)
        .grid_rows({GridTrack::px(80)}).child(div().h_pct(75).child(photo())).build();
    auto& grid = dynamic_cast<GridElement&>(*root);
    // Reflow after changing only the track. Neither the Grid's own height
    // nor the image's natural width should fix its intrinsic contribution.
    for (float row : {80.0F, 120.0F}) {
      auto tracks = grid.grid_template();
      tracks.rows = {GridTrack::px(row)};
      grid.set_grid_template(std::move(tracks));
      const auto layout = grid.layout_grid({.constraints = {.max_size = {250, 200}}});
      const float image_height = row * 0.75F * 0.5F;
      if (layout.box.size.width != 3 * image_height || layout.box.size.height != 140)
        throw std::runtime_error(std::string(css) + ": nested image did not size the grid");
      expect(root, 0, {{0, 0}, {3 * image_height, row * 0.75F}});
      check(*grid.children().front(), 3 * image_height, image_height);
    }
  }
  auto fixed = div().css_grid().grid_cols({GridTrack::px(0)}).grid_rows({GridTrack::px(48)})
      .child(div().py(4).child(photo())).build();
  (void)fixed->layout({});
  check(*grid_node(fixed).children().front(), 60, 20);
  auto plain = div().child(photo()).build();
  (void)plain->layout({.constraints = {.min_size = {36, 48}, .max_size = {36, 48}}});
  check(*plain, 18, 6);
  auto legacy = div().grid().grid_cols({GridTrack::px(36)}).grid_rows({GridTrack::px(48)})
      .child(div().child(photo())).build();
  (void)legacy->layout({});
  check(*grid_node(legacy).children().front(), 18, 6);
}

void ratio() {
  const ImageAssetDescriptor asset{.id = ImageAssetId{2}, .logical_size = {200, 100}};
  auto photo = image(asset).build();
  photo->set_grid_placement(placement("width:calc(50% + 20px)"));
  auto root = div().css_grid().grid_cols({GridTrack::min_content()})
      .child(std::move(photo)).build();
  if (grid_node(root).layout_grid({}).columns.resolved_css() != "20px")
    throw std::runtime_error("compressible image lost its absolute minimum");
  expect(root, 0, {{0, 0}, {30, 15}});
  grid_node(root).children().front()->set_grid_placement(placement("width:0;height:30px"));
  (void)root->layout({});
  expect(root, 0, {{0, 0}, {0, 30}});

  auto item = div().css_grid().size(200, 80)
      .child(div().grid_placement(placement(
          "height:calc(50% - 5px);aspect-ratio:2;justify-self:start"))).build();
  (void)item->layout({});
  expect(item, 0, {{0, 0}, {70, 35}});

  // alignment/grid-item-aspect-ratio-justify-self-001.html: a cyclic
  // preferred block size must not suppress the normal inline stretch.
  for (const std::string height : {"100%", "calc(100% + 0px)"}) {
    auto css = "aspect-ratio:1/2;height:" + height;
    auto box = div().css_grid().size(24, 32)
        .child(div().grid_placement(placement(css))).build();
    (void)box->layout({});
    expect(box, 0, {{0, 0}, {24, 48}});
    grid_node(box).children().front()->set_grid_placement(placement(css + ";justify-self:center"));
    (void)box->layout({});
    expect(box, 0, {{4, 0}, {16, 32}});
  }
}

} // namespace

int main() {
  try {
    declarations();
    containing_inline_size();
    minimum_contribution();
    definite_area();
    inset_percentages();
    intrinsic_sizes();
    intrinsic_maxima();
    vertical_keywords();
    signed_intrinsic_size();
    failed_measurement();
    zero_area_image();
    cyclic_image_contributions();
    ratio_text_contributions();
    ratio_transfer_limits();
    descendant_percentage();
    descendant_image();
    ratio();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
