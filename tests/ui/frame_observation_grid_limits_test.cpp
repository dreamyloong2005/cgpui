#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {
using namespace cgpui;

enum class Example { named, lanes, collapse, probes, siblings, areas, inset, transfer, exchange };

class Scene final : public View {
 public:
  explicit Scene(Example example) : example_(example) {}
  AnyElement render(ViewContext&) override;
  void paint(PaintList&, Size) override {}

 private:
  Example example_;
};

// Probe and then replace the same tree, without a new frame between layouts.
class Remeasure final : public StyledElement {
 public:
  Remeasure(AnyElement inner, Size probe, Size final_size)
      : StyledElement(Style{}, std::move(inner)), probe_(probe), final_(final_size) {}
  LayoutOutput layout(LayoutInput input) const override {
    input.constraints = {probe_, probe_};
    (void)child()->layout(input);
    input.constraints = {final_, final_};
    const auto out = child()->layout(input);
    child()->place_layout({{}, out.size});
    set_layout_bounds({{}, out.size});
    return out;
  }
 private:
  Size probe_, final_;
};

AnyElement Scene::render(ViewContext&) {
  using T = GridTrack;
  if (example_ == Example::named) {
    return grid().key("root").grid_template({
        .columns = {T::px(30)}, .rows = {T::px(30)}, .column_names = {{"named"}}}).build();
  }
  if (example_ == Example::areas) {
    auto t = parse_grid_template("grid:10px / [first] repeat(2,[a] 5px [b]) [last];grid-auto-columns:20px").value();
    return grid().grid_template(t).grid_areas({"foo bar"})
        .child(div().col_start(-4)).child(div().col_start(3)).build();
  }
  if (example_ == Example::inset) {
    return grid().grid_cols({T::px(20), T::px(100)}).column_gap(5).grid_rows({T::px(30)})
        .child(grid().subgrid_cols().col_span_full().pl(34).child(div().col_start(2))).build();
  }
  if (example_ == Example::lanes) {
    auto t = parse_grid_template("display:grid-lanes;grid-template-columns:30px 50px;row-gap:5px",
                                 {.profile = GridCssProfile::lanes}).value();
    auto floating = grid().grid_template({.columns = {T::px(15)}, .rows = {T::px(10)}}).size(15, 10).build();
    floating->set_position(Position::absolute);
    floating->set_grid_placement(parse_grid_placement("grid-column:2/3;left:5px;top:3px").value());
    return grid().grid_template(t).size(80, 40).child(div().h(12)).child(std::move(floating)).build();
  }
  if (example_ == Example::probes) {
    auto t = parse_grid_template("display:grid;grid-template-columns:repeat(auto-fill,40px);"
                                 "grid-template-rows:30px").value();
    return std::make_unique<Remeasure>(grid().grid_template(t).build(), Size{40, 30}, Size{120, 30});
  }
  if (example_ == Example::transfer || example_ == Example::exchange) {
    const GridRepeat fill{.tracks = {T::px(40)}, .names = {{"n"}}, .mode = T::Repeat::fill};
    const GridTemplate across{.rows = {T::percent(100)}, .column_repeats = {fill}};
    const GridTemplate down{.columns = {T::px(40)}, .row_repeats = {fill}};
    const GridTemplate cell{.columns = {T::percent(100)}, .rows = {T::percent(100)}};
    const bool siblings = example_ == Example::exchange;
    auto parent = grid().grid_template(siblings ? cell : across)
        .child(grid().grid_template(down).col_start(1).row_start(1));
    auto tree = siblings ? std::move(parent).child(grid().grid_template(across).col_start(1).row_start(1)).build()
                         : std::move(parent).build();
    return std::make_unique<Remeasure>(std::move(tree), Size{160, 40}, Size{40, 160});
  }
  if (example_ == Example::siblings) {
    auto root = std::make_unique<VerticalStackElement>();
    for (auto key : {"first", "second"})
      root->append_child(grid().key(key).grid_template({.columns = {T::px(30)}, .rows = {T::px(30)}}).build());
    return root;
  }
  auto t = parse_grid_template("display:grid;grid-template-columns:repeat(auto-fit,30px);"
                               "grid-template-rows:30px;column-gap:5px").value();
  return grid().grid_template(t).size(100, 30).child(div().col_start(1)).child(div().col_start(3)).build();
}

std::shared_ptr<const FrameSample> observe(Example example, std::size_t tracks, std::size_t bytes = 4096) {
  TestApp app;
  FrameObserver observer(app, {.max_string_bytes = bytes, .max_grid_tracks = tracks});
  auto window = app.open_window(WindowOptions{}.size(200, 150), std::make_unique<Scene>(example));
  window.draw_frame();
  auto frame = observer.latest(window);
  if (!frame) throw std::runtime_error("optional grid exhausted the node budget");
  return frame;
}

void remeasured(Example example) {
  // Five names, two bytes each. The first child grows from 2 to 5 tracks
  // while either its parent or its later sibling shrinks from 5 to 2.
  const bool siblings = example == Example::exchange;
  const auto tracks = siblings ? 9U : 7U;
  for (const auto& frame : {observe(example, 12), observe(example, tracks), observe(example, 12, 10)}) {
    if (frame->grid_samples_incomplete || frame->grids.size() != (siblings ? 3U : 2U))
      throw std::runtime_error("previous grid subtree consumed final track or line-name budget");
    const auto& growing = frame->grids.at(1);
    const auto& shrinking = frame->grids.at(siblings ? 2 : 0);
    if (growing.node != 2 || growing.rows.tracks.size() != 4 || growing.rows.tracks[3].bounds.origin.y != 120 ||
        growing.rows.names.at(3).at(0) != "n" || shrinking.columns.tracks.size() != 1 ||
        shrinking.columns.names.at(0).at(0) != "n")
      throw std::runtime_error("nested grid kept probe geometry or names");
  }
}
} // namespace

int main() {
  for (auto bytes : {4, 6, 9, 10}) {
    const auto frame = observe(Example::named, 2, bytes);
    const bool omitted = bytes < 10; // Four node bytes and one five-byte line name plus terminator.
    if (frame->nodes.at(0).key != "root" || frame->grid_samples_incomplete != omitted ||
        frame->grids.empty() != omitted)
      throw std::runtime_error("node strings did not have priority over placement names");
  }
  const auto lanes = observe(Example::lanes, 4);
  const auto& lane = lanes->grids.at(0);
  if (lanes->grid_samples_incomplete || lane.columns.tracks.size() != 2 || lane.columns.stacking ||
      !lane.rows.stacking || lane.rows.gap != 5 || !lane.rows.tracks.empty() || !lane.rows.names.empty())
    throw std::runtime_error("stacking axis was treated as tracks");
  const auto& floating = lanes->grids.at(1);
  if (floating.node != 2 || floating.content.origin.x != 35 || floating.content.origin.y != 3)
    throw std::runtime_error("lost nested absolute grid in lanes");

  const auto fit = observe(Example::collapse, 4);
  const auto& cols = fit->grids.at(0).columns;
  if (cols.tracks.size() != 3 || !cols.tracks[1].collapsed || cols.tracks[1].bounds.size.width != 0 ||
      cols.tracks[2].bounds.origin.x != 35 || cols.tracks[0].separation_after != 0 ||
      cols.tracks[1].separation_after != 5)
    throw std::runtime_error("auto-fit collapsed gutter geometry");
  const auto small = observe(Example::probes, 2);
  const auto full = observe(Example::probes, 4);
  if (!small->grids.empty() || !small->grid_samples_incomplete || full->grids.at(0).columns.tracks.size() != 3)
    throw std::runtime_error("an oversized final pass revealed the stale probe");
  remeasured(Example::transfer);
  remeasured(Example::exchange);
  const auto pair = observe(Example::siblings, 3);
  if (!pair->grid_samples_incomplete || pair->grids.size() != 1 || pair->nodes.size() != 3 ||
      pair->nodes.at(pair->grids[0].node).key != "first")
    throw std::runtime_error("the track budget is per frame, not per grid");
  const auto areas = observe(Example::areas, 5);
  const auto& axis = areas->grids.at(0).columns;
  if (axis.explicit_start != 1 || axis.explicit_count != 2 || axis.tracks.size() != 4 ||
      axis.tracks[1].bounds.origin.x != 20 || axis.tracks[3].bounds.size.width != 20 ||
      !std::ranges::contains(axis.names.at(1), "first") || !std::ranges::contains(axis.names.at(1), "foo-start") ||
      !std::ranges::contains(axis.names.at(3), "bar-end"))
    throw std::runtime_error("implicit track indices or generated placement names");
  const auto inset = observe(Example::inset, 6);
  const auto& shared = inset->grids.at(1).columns;
  if (!shared.inherited || shared.tracks[0].bounds.size.width != 0 || shared.tracks[0].collapsed ||
      shared.tracks[0].separation_after != -9 || shared.tracks[1].bounds.origin.x != 25)
    throw std::runtime_error("a signed edge inset is not a collapsed auto-fit track");
}
