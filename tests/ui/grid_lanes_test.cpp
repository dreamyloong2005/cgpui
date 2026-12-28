#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lanes.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;

GridTemplate lanes(std::string_view css) {
  return parse_grid_template(css, {.profile = GridCssProfile::lanes}).value();
}

void intrinsic() {
  const GridLaneItem item[]{{{}, 30, 30, 30, 12}};
  const auto fill = lanes("grid-template-columns:repeat(auto-fill,[x] auto [y])");
  auto r = layout_grid_lanes(fill, item, {.available = 100}).value();
  if (r.tracks.sizes.size() != 3 || r.tracks.sizes[0] < 33 || r.tracks.sizes[1] > 34 ||
      r.tracks.names[1] != std::vector<std::string>{"y", "x"})
    throw std::runtime_error("hypothetical auto-repeat sizing");
  const auto fit = lanes("grid-template-rows:repeat(auto-fit,max-content)");
  r = layout_grid_lanes(fit, item, {.columns = false, .available = 100}).value();
  if (r.tracks.resolved_css() != "30px 0px 0px")
    throw std::runtime_error("auto-fit must retain empty lines");
  const auto mixed = lanes("grid-template-columns:repeat(auto-fill,20px max-content)");
  r = layout_grid_lanes(mixed, item, {.available = 110}).value();
  if (r.tracks.resolved_css() != "20px 30px 20px 30px")
    throw std::runtime_error("auto placements must contribute to each possible track");
}

void repeat_constraints() {
  const GridLaneItem text[]{{{}, 90, 120, -1, 20}};
  auto fill = GridTemplate::css();
  fill.columns = {GridTrack::auto_fill(GridTrack::auto_size())};
  auto r = layout_grid_lanes(fill, text, {.available = 360}).value();
  if (r.tracks.resolved_css() != "120px 120px 120px")
    throw std::runtime_error("auto-repeat used min-content instead of intrinsic maximum");
  const GridLaneItem span[]{{{}, 90, 120, -1, 20}, {{{.span = 2}}, 200, 200, 200, 20}};
  for (auto repeat : {"repeat(2, 50px) repeat(auto-fill, auto)",
                      "repeat(auto-fill, auto) repeat(2, 50px)"}) {
    const auto grid = lanes(std::string("grid-template-columns:") + repeat);
    r = layout_grid_lanes(grid, span, {.available = 505}).value();
    if (r.tracks.sizes.size() != 4) throw std::runtime_error("repeat-boundary spanner");
  }
  const auto rows = lanes("grid-template-rows:repeat(auto-fill,100px)");
  r = layout_grid_lanes(rows, {}, {.columns = false, .intrinsic = true, .minimum = 220}).value();
  if (r.grid_size != 300 || r.tracks.sizes.size() != 3)
    throw std::runtime_error("indefinite grid axis with minimum");
  r = layout_grid_lanes(rows, {}, {.columns = false, .intrinsic = true, .maximum = 220}).value();
  if (r.grid_size != 200 || r.tracks.sizes.size() != 2)
    throw std::runtime_error("indefinite grid axis with maximum");

  const GridLaneItem mixed[]{{{}, 100, 100, -1, 10}, {{}, 30, 110, 0, 10}};
  r = layout_grid_lanes(lanes("grid-template-columns:auto"), mixed, {.available = 60}).value();
  if (r.areas[0].grid_size != 100)
    throw std::runtime_error("automatic minimum lost to explicit minimum in same span group");
}

void intrinsic_repeat_basis() {
  const auto span = parse_grid_placement("grid-column:1 / -1").value();
  for (auto mode : {"max-content", "min-content"}) {
    const auto grid = lanes(std::string("inline-size:") + mode +
        ";grid-template-columns:repeat(auto-fill,20px) minmax(min-content,40px)");
    for (auto width : {100.F, 80.F, 60.F}) {
      GridLaneItem items[]{{span, width, width, width, 30}, {.stacking_size = 5}};
      const auto r = layout_grid_lanes(grid, items, {.intrinsic = true}).value();
      const int count = static_cast<int>((width - 40) / 20) + 1;
      if (r.grid_size != width || r.tracks.explicit_count != count ||
          r.tracks.sizes.back() != 40 || r.areas[0].span != count ||
          r.areas[1].stacking_offset != 30)
        throw std::runtime_error("unresolved intrinsic repeat basis or stale negative line");
    }
  }
  const auto rows = lanes("block-size:max-content;grid-template-rows:"
                          "repeat(auto-fill,20px) minmax(min-content,40px)");
  GridLaneItem row[]{{parse_grid_placement("grid-row:1/-1").value(), 100, 100, 100, 30}};
  const auto r = layout_grid_lanes(rows, row, {.columns = false, .intrinsic = true}).value();
  if (r.tracks.resolved_css() != "20px 80px")
    throw std::runtime_error("an automatic block size cannot supply a definite repeat basis");
}

void reverse() {
  const auto grid = lanes("grid-template-columns:repeat(5,10px)");
  GridLaneItem items[]{{}, {.placement = {.column = {.span = 2}}}, {}, {}};
  auto r = layout_grid_lanes(grid, items, {.available = 50, .track_reverse = true}).value();
  if (r.areas[0].track != 4 || r.areas[1].track != 2 ||
      r.areas[2].track != 1 || r.areas[3].track != 0)
    throw std::runtime_error("reverse cursor must be the previous trailing line");
}

void dense_ties() {
  const auto grid = lanes("grid-template-rows:repeat(3, 50px)");
  // Rows 1 and 2 end at 45px. A bridge from row 3 leaves a hole in
  // row 2 at exactly the same position as normal placement in row 1.
  GridLaneItem items[]{{parse_grid_placement("grid-row:1 / span 2").value(), 0, 0, -1, 45},
                       {parse_grid_placement("grid-row:3").value(), 0, 0, -1, 80},
                       {parse_grid_placement("grid-row:2 / span 2").value(), 0, 0, -1, 10},
                       {.stacking_size = 10}};
  for (bool reverse : {false, true}) {
    auto r = layout_grid_lanes(grid, items, {.columns = false, .available = 150,
                               .dense = true, .track_reverse = reverse}).value();
    if (r.areas[3].track != (reverse ? 1 : 0) || r.areas[3].stacking_offset != 45)
      throw std::runtime_error("equal-position opening must win only in earlier track order");
  }

  // A lower opening does not qualify, even when it is within tolerance.
  items[0].placement = parse_grid_placement("grid-row:2").value();
  items[0].stacking_size = 5;
  auto r = layout_grid_lanes(grid, items, {.columns = false, .available = 150,
                             .fit_tolerance = 5, .dense = true, .track_reverse = true}).value();
  if (r.areas[3].track != 0 || r.areas[3].stacking_offset != 0)
    throw std::runtime_error("fit tolerance must not lower a dense placement");
}

void baselines() {
  const auto row = lanes("align-items:baseline;grid-template-rows:repeat(2,minmax(0px,auto))");
  const auto item = [](std::string_view css, float height, float distance, float edges = 0) {
    return GridLaneItem{parse_grid_placement(css).value(), height, height, -1, 60,
                        GridLaneBaseline{distance, edges}};
  };
  GridLaneItem items[]{item("grid-row:1/3", 60, 56, 40), item("grid-row:1", 20, 16),
                       item("grid-row:2", 20, 16)};
  GridLaneOptions opts{.columns=false, .intrinsic=true};
  auto out = layout_grid_lanes(row, items, opts).value();
  if (out.tracks.sizes != std::vector<float>{60, 20} || out.areas.at(1).baseline_shift != 40 ||
      out.areas.at(2).baseline_shift)
    throw std::runtime_error("first baseline across spans, separate row groups");
  // A negative margin (-50px) changes both the outer contribution and
  // the distance of the first Ahem baseline from that margin edge.
  items[0] = item("grid-row:1/3", 10, 6);
  out = layout_grid_lanes(row, items, opts).value();
  if (out.tracks.sizes != std::vector<float>{20, 20} || out.areas.at(0).baseline_shift != 10)
    throw std::runtime_error("negative baseline margin");
  const auto last = lanes("justify-items:last baseline;grid-template-columns:auto auto");
  items[0] = item("grid-column:1/3", 40, 19);
  items[1] = item("grid-column:2", 20, 6);
  items[2] = item("grid-column:1;justify-self:start", 30, 21);
  out = layout_grid_lanes(last, items, {.intrinsic=true}).value();
  if (out.areas[1].baseline_shift != 13 || out.areas[2].baseline_shift ||
      out.tracks.sizes != std::vector<float>{30, 33})
    throw std::runtime_error("last baseline must group by end line");
  items[1].baseline->distance = std::numeric_limits<float>::quiet_NaN();
  if (layout_grid_lanes(last, items, {})) throw std::runtime_error("invalid lane baseline");
}

void virtual_baselines() {
  auto auto_row = lanes("grid-template-rows:minmax(0,auto) 30px minmax(0,auto);align-items:baseline");
  const auto item = [](float h, float d, std::string_view css = {}) {
    return GridLaneItem{parse_grid_placement(css).value(), h, h, -1, 60, GridLaneBaseline{d}};
  };
  GridLaneItem items[]{item(20,16), item(20,16), item(30,24), item(65,57,"grid-row:span 2"),
                       item(25,16,"grid-row:3")};
  auto out = layout_grid_lanes(auto_row, items, {.columns=false, .intrinsic=true}).value();
  if (out.tracks.sizes != std::vector<float>{63, 30, 35} || out.areas[0].baseline_shift != 41 ||
      out.areas[1].baseline_shift || out.areas[4].baseline_shift != 8)
    throw std::runtime_error("virtual baseline sizing or actual baseline placement");
}

void orthogonal_baselines() {
  const auto grid = lanes("grid-template-columns:minmax(auto,0);justify-items:baseline");
  const auto p = parse_grid_placement("writing-mode:vertical-rl").value();
  GridLaneItem items[]{{p,50,50,-1,50,GridLaneBaseline{0,25}},
                       {p,50,50,-1,50,GridLaneBaseline{50,25}}};
  const auto layout = layout_grid_lanes(grid, items, {}).value();
  // The group needs 100px. Safe self-start is physical right for
  // vertical-rl, but overflow moves the group to the Grid's left edge.
  if (layout.tracks.sizes != std::vector<float>{75} ||
      grid_lane_margin_box(grid, layout, 0, p, {50,50}).value().origin.x != 0 ||
      grid_lane_margin_box(grid, layout, 1, p, {50,50}).value().origin.x != 50)
    throw std::runtime_error("opposite flow must preserve the group and clamp the shimmed minimum");
  const auto wide = lanes("grid-template-columns:125px;justify-items:baseline");
  const auto roomy = layout_grid_lanes(wide, items, {}).value();
  if (grid_lane_margin_box(wide, roomy, 0, p, {50,50}).value().origin.x != 25 ||
      grid_lane_margin_box(wide, roomy, 1, p, {50,50}).value().origin.x != 75)
    throw std::runtime_error("opposite flow must align from the end when the group fits");
  const auto fixed = lanes("grid-template-columns:20px;justify-items:baseline");
  const auto single = layout_grid_lanes(fixed, std::span(items, 1), {}).value();
  if (grid_lane_margin_box(fixed, single, 0, p, {50,50}).value().origin.x != 0)
    throw std::runtime_error("unshared reverse baseline must use safe fallback");
}

void lane_style() {
  const auto from = lanes("grid-lanes:row fill-reverse repeat(2, 50px);fit-tolerance:10px");
  const auto to = lanes("grid-lanes:row fill-reverse repeat(2, 50px);fit-tolerance:30%");
  const auto sample = interpolate_grid(from, to, .5F);
  if (!sample.lanes || sample.lanes->tolerance.value != 15 || sample.lanes->tolerance.offset != 5)
    throw std::runtime_error("interpolating a lane length and percentage");
  const GridLaneItem items[]{{.stacking_size=25}, {.stacking_size=10}, {.stacking_size=5}};
  auto r = layout_grid_lanes(sample, items, {.available=100, .stacking_extent=45}).value();
  if (r.areas[0].stacking_offset != 20 || r.areas[2].track != 0 || r.areas[2].stacking_offset != 15)
    throw std::runtime_error("reversed fill with 20px tolerance");
  r = layout_grid_lanes(from, items, {.available=100}).value();
  if (r.areas[2].track != 1 || r.areas[2].stacking_offset != 10)
    throw std::runtime_error("reversed fill with 10px tolerance");
}

void safe_stacking() {
  const GridLaneItem items[]{{.stacking_size=40}, {.stacking_size=40}};
  for (bool columns : {true, false}) {
    const auto css = columns ? "grid-template-columns:40px;gap:4px;align-content:"
                             : "grid-template-rows:40px;gap:4px;justify-content:";
    const auto origin = [&](std::string_view value, bool reverse, float extent) {
      auto t = lanes(std::string(css) + std::string(value));
      t = lanes(serialize_grid_css(t));
      return layout_grid_lanes(t, items, {.columns=columns, .available=40,
          .fill_reverse=reverse, .stacking_extent=extent}).value().stacking_start;
    };
    for (auto align : {"safe start", "safe center", "safe end", "safe flow-start", "safe flow-end",
                       "space-between", "space-around", "space-evenly"}) {
      if (origin(align, true, 60) != -24 || origin(align, false, 60) != 0)
        throw std::runtime_error("overflow safety did not preserve the stacking flow-start edge");
    }
    if (origin("unsafe start", true, 60) != 0 || origin("center", true, 60) != -12 ||
        origin("safe start", true, 100) != 0 || origin("safe center", true, 100) != 8 ||
        origin("safe end", true, 100) != 16 || origin("safe flow-start", true, 100) != 16 ||
        origin("space-between", true, 100) != 16 || origin("space-between", false, 100) != 0 ||
        origin("space-evenly", true, 100) != 8 || origin("space-around", true, 100) != 8)
      throw std::runtime_error("stacking safety changed non-overflowing or unsafe placement");
  }
}

void stacking() {
  const auto grid = lanes("grid-template-columns:repeat(2,40px);gap:5px");
  GridLaneItem items[]{{.stacking_size = 60}, {.stacking_size = 20},
                       {.placement = {.column = {.span = 2}}, .stacking_size = 50},
                       {.stacking_size = 15}};
  auto r = layout_grid_lanes(grid, items, {.available = 85}).value();
  if (r.areas[1].grid_offset != 45 || r.areas[2].grid_size != 85 ||
      r.areas[2].stacking_offset != 65 || r.areas[3].stacking_offset != 120 ||
      r.stacking_size != 135)
    throw std::runtime_error("lane running positions");
  r = layout_grid_lanes(grid, items, {.available = 85, .dense = true}).value();
  if (r.areas[3].track != 1 || r.areas[3].stacking_offset != 25 || r.stacking_size != 115)
    throw std::runtime_error("dense skipped space");
  items[0].placement.column.end = 1;
  r = layout_grid_lanes(grid, items, {.available = 85}).value();
  if (r.tracks.explicit_start != 1 || r.areas[0].track != 0)
    throw std::runtime_error("implicit prefix");
}

} // namespace

int main() {
  try {
    intrinsic();
    repeat_constraints();
    intrinsic_repeat_basis();
    reverse();
    dense_ties();
    baselines();
    virtual_baselines();
    orthogonal_baselines();
    lane_style();
    safe_stacking();
    stacking();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
