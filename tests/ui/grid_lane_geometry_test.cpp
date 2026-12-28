#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_inheritance.hpp"
#include "cgpui/ui/grid_lane_scrollport.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;
constexpr GridCssContext draft{.profile=GridCssProfile::lanes};

void aligned() {
  for (const auto rtl : {false, true}) {
    auto lanes = parse_grid_template("display:grid-lanes;grid-template-rows:50px 50px;"
                                     "gap:10px", draft).value();
    lanes.rtl = rtl;
    const GridLaneItem last[]{{.placement={.justify_self=GridAlign::end}, .stacking_size=20},
                              {.stacking_size=100}};
    const auto range = layout_grid_lanes(lanes, last,
        {.columns=false, .available=110, .stacking_extent=300,
         .last_edge=GridLaneLastEdge::occupied_range}).value();
    const auto box = grid_lane_margin_box(lanes, range, 0, last[0].placement, {20, 50}).value();
    if (box.origin.x != (rtl ? 200 : 80) || range.stacking_size != 100)
      throw std::runtime_error("last subject aligned to unused container space");
  }
  const auto grid = parse_grid_template("display:grid-lanes;grid-template-columns:40px 40px;"
      "gap:5px;align-content:center;align-items:end;fit-tolerance:0px", draft).value();
  const GridLaneItem items[]{{.stacking_size=20}, {.stacking_size=35},
                             {.placement={.column={.span=2}}, .stacking_size=20}};
  const auto result = layout_grid_lanes(grid, items, {.available=85, .stacking_extent=100}).value();
  if (result.stacking_size != 60 || result.stacking_start != 20 ||
      result.areas[0].stacking_offset != 35 || result.areas[1].stacking_offset != 20 ||
      result.areas[2].stacking_offset != 60)
    throw std::runtime_error("align range and adjacent gap independently");
  const auto p = parse_grid_placement("grid-column:2 / 3;grid-row:-2 / -1").value();
  const auto block = grid_lane_containing_block(grid, result, p, EdgeSizes::all(10)).value();
  if (block.origin.x != 45 || block.origin.y != 20 || block.size.width != 40 || block.size.height != 60)
    throw std::runtime_error("stacking edges must follow the aligned range");
  const auto full = grid_lane_containing_block(grid, result, {}, EdgeSizes::all(10)).value();
  if (full.origin.y != -10 || full.size.height != 120)
    throw std::runtime_error("stacking auto edges use padding");
}

void shared_containing_block() {
  const auto grid = parse_grid_template("display:grid-lanes;grid-template-columns:repeat(3,30px)", draft).value();
  const auto child = parse_grid_template("display:grid-lanes;grid-template-columns:subgrid", draft).value();
  const GridLaneItem items[]{{.placement={.column={.span=3}}, .stacking_size=40}};
  const auto parent = layout_grid_lanes(grid, items, {.available=90}).value();
  auto layout = layout_inherited_grid_lanes(grid, parent, 0, child, {}, {.right=36}, {}).value();
  const auto p = parse_grid_placement("grid-column:2/-1").value();
  const auto block = grid_lane_containing_block(child, layout, p).value();
  if (layout.tracks.sizes.back() != 0 || block.origin.x != 30 || block.size.width != 24)
    throw std::runtime_error("clamped track moved the final shared line");
  layout.shared_sizes.pop_back();
  if (grid_lane_containing_block(child, layout, p))
    throw std::runtime_error("incomplete shared geometry");
}

void preserve_measured_size() {
  const auto vertical = parse_grid_template("display:grid-lanes;writing-mode:vertical-rl;"
      "grid-template-rows:repeat(4,20px);gap:1px;align-content:space-between", draft).value();
  const GridLaneItem item[]{{.placement=parse_grid_placement("grid-row:3").value(), .stacking_size=9}};
  const auto frame = layout_grid_lanes(vertical, item, {.columns=false, .available=100}).value();
  const auto origin = grid_lane_margin_box(vertical, frame, 0, {}, {20, 9}).value().origin;
  if (origin.x != 100 - frame.areas[0].grid_offset - 20)
    throw std::runtime_error("mirroring a fractional row gap rounded the far edge first");
  GridLaneLayout layout;
  layout.grid_size = layout.stacking_extent = 2'000'000;
  layout.areas.push_back({.grid_offset=1'000'000, .grid_size=20, .stacking_offset=1'000'000});
  for (bool columns : {false, true}) {
    layout.columns = columns;
    for (bool rtl : {false, true}) {
      auto grid = GridTemplate::css();
      grid.rtl = rtl;
      const Size measured{0.01F, 14.4466152F};
      const auto box = grid_lane_margin_box(grid, layout, 0, {}, measured).value();
      if (box.size.width != measured.width || box.size.height != measured.height)
        throw std::runtime_error("lane origin rounded the measured outer size");
    }
  }
}

void margins_and_insets() {
  const auto grid = parse_grid_template("display:grid-lanes;grid-template-columns:60px 60px;"
      "direction:rtl;align-items:start", draft).value();
  const auto p = parse_grid_placement("margin-left:auto;margin-top:auto;"
                                     "left:10%;right:25%;bottom:5%").value();
  const GridLaneItem items[]{{.placement=p, .stacking_size=20}, {.stacking_size=50}};
  const auto result = layout_grid_lanes(grid, items, {.available=120, .stacking_extent=200}).value();
  const auto box = grid_lane_margin_box(grid, result, 0, p, {10, 20}).value();
  if (result.areas[0].stacking_offset != 30 || result.stacking_size != 50 ||
      box.origin.x != 95 || box.origin.y != 20)
    throw std::runtime_error("auto margins must precede relative offsets in the physical axes");
  if (grid_lane_margin_box(grid, result, 0, p, {-1, 2}))
    throw std::runtime_error("negative margin box");
}

void placed_edges() {
  const auto grid = parse_grid_template("grid-template-columns:1fr").value();
  StyledElement child(Style{});
  const auto placement = parse_grid_placement("margin-left:10%;padding-top:5%;left:10%").value();
  child.set_grid_placement(placement);
  const GridLaneItem items[]{{.placement=placement, .stacking_size=25}};
  for (float width : {100.F, 60.F, 120.F}) {
    const auto result = layout_grid_lanes(grid, items, {.available=width}).value();
    const auto box = place_grid_lane_item(grid, result, 0, child, {width, 25}, {2, 3}).value();
    if (box.origin.x != width / 10 + 2 || box.origin.y != 3 || child.style().margin.left != width / 10 ||
        child.style().padding.top != width / 20 || child.style_state().base.margin.left != 0 ||
        child.layout_bounds()->origin.x != box.origin.x)
      throw std::runtime_error("lane edges were not resolved at the current track width");
    if (place_grid_lane_item(grid, result, 1, child, {width, 25}))
      throw std::runtime_error("missing lane area");
  }
}

void signed_margins() {
  auto grid = parse_grid_template("grid-template-columns:40px;row-gap:5px").value();
  Style s;
  s.preferred_size.height = 15;
  s.margin = {.top=-60, .bottom=-10};
  s.background_color = rgb(10, 20, 30);
  StyledElement child(s);
  child.assign_id({9});
  const GridLaneItem items[]{{.stacking_size=80}, {.stacking_size=-55}, {.stacking_size=20}};
  for (bool reverse : {false, true, false}) {
    const auto lanes = layout_grid_lanes(grid, items,
        {.available=40, .fill_reverse=reverse, .stacking_extent=110}).value();
    const auto box = place_grid_lane_item(grid, lanes, 1, child, {40, 0}).value();
    if (lanes.stacking_size != 110 || lanes.areas[2].stacking_offset != (reverse ? 0 : 90) ||
        box.origin.y != (reverse ? 25 : 85) || child.style_state().base.margin.top != -60)
      throw std::runtime_error("signed margin moved the packing cursor or changed the authored style");
    const float y = reverse ? 20 : 25;
    PaintList paint;
    child.paint(paint);
    if (paint.commands().size() != 1 || paint.commands()[0].solid_rect.rect.origin.y != y ||
        paint.commands()[0].solid_rect.rect.size.height != 15 ||
        child.hit_test({10, y + 14}).value != 9 || child.hit_test({10, y + 16}).value)
      throw std::runtime_error("a zero packing size must retain the actual border box");
  }
}

void flow_alignment() {
  const auto check = [](std::string_view alignment, float start, float short_item) {
    const auto style = std::string("display:grid-lanes;grid-lanes-direction:column fill-reverse;") +
        "grid-template-columns:20px 20px;align-content:" + std::string(alignment) +
        ";align-items:" + std::string(alignment);
    const auto t = parse_grid_template(style, draft).value();
    const GridLaneItem items[]{{.stacking_size=20}, {.stacking_size=40}};
    const auto out = layout_grid_lanes(t, items, {.available=40, .stacking_extent=100}).value();
    if (out.stacking_start != start || out.areas[0].stacking_offset != short_item ||
        out.areas[1].stacking_offset != start)
      throw std::runtime_error("incorrect reverse flow alignment: " + style);
  };
  check("start", 0, 0);
  check("flow-start", 60, 80);
  check("flex-start", 60, 80);
  check("safe flow-start", 60, 80);
  check("end", 60, 80);
  check("flow-end", 0, 0);
  check("flex-end", 0, 0);
}

void track_alignment() {
  for (const bool columns : {false, true}) {
    const auto axis = columns ? "columns" : "rows";
    const auto align = columns ? "justify" : "align";
    auto t = parse_grid_template(std::string("grid-template-") + axis + ":40px;" +
          align + "-content:flow-start;" + align + "-items:flow-start", draft).value();
    const GridLaneItem single[]{{.stacking_size=20}};
    const auto origin = [&](bool reverse, bool fill, float room, float extent, GridPlacement p = {}) {
      const auto out = layout_grid_lanes(t, single,
          {.columns=columns, .available=room, .track_reverse=reverse, .fill_reverse=fill}).value();
      const auto box = grid_lane_margin_box(t, out, 0, p, {extent, extent}).value();
      return columns ? box.origin.x : box.origin.y;
    };
    GridPlacement opposite;
    (columns ? opposite.justify_self : opposite.align_self) = GridAlign::flow_end;
    if (origin(true, false, 100, 10) != 90 || origin(false, true, 100, 10) != 0 ||
        origin(true, true, 100, 10, opposite) != 60 || origin(false, false, 100, 10, opposite) != 30)
      throw std::runtime_error("lane track and stacking flow alignment must be independent");
    if (origin(true, false, 30, 60) != -30)
      throw std::runtime_error("unsafe flow-start must overflow at reverse track end");
    (columns ? t.justify_items : t.align_items) = GridAlign::safe_flow_start;
    (columns ? t.justify_content : t.align_content) = GridDistribution::safe_flow_start;
    if (origin(true, false, 30, 60) != 0)
      throw std::runtime_error("safe flow-start must not overflow at reverse track end");
  }
}

void trailing_alignment() {
  for (bool reverse : {false, true}) {
    const auto t = parse_grid_template("grid-template-columns:20px 20px;align-items:center").value();
    GridLaneItem items[]{{.stacking_size=20}, {.stacking_size=40},
                         {.placement={.column={.span=2}}, .stacking_size=10}};
    GridLaneOptions options{.available=40, .fill_reverse=reverse, .stacking_extent=100};
    auto result = layout_grid_lanes(t, items, options).value();
    if (result.stacking_size != 50 || result.areas[0].stacking_offset != (reverse ? 70 : 10) ||
        result.areas[2].stacking_offset != (reverse ? 25 : 65))
      throw std::runtime_error("last subject must include the unallocated trailing space");
    items[2].placement.align_self = GridAlign::stretch;
    items[2].stacking_maximum = 100;
    result = layout_grid_lanes(t, items, options).value();
    if (result.areas[2].stacking_size != 60 ||
        result.areas[2].stacking_offset != (reverse ? 0 : 40) || result.stacking_size != 50)
      throw std::runtime_error("stretch changed occupied range or lost trailing space");
    options.stacking_extent = 30;
    result = layout_grid_lanes(t, items, options).value();
    if (result.areas[2].stacking_size != 10)
      throw std::runtime_error("overflow should not shrink the final item");
  }
}

void scrollbar_feedback() {
  const auto grid = parse_grid_template("display:grid-lanes;grid-template-columns:96px", draft).value();
  const GridLaneItem items[]{{.stacking_size=64}};
  const Size outer[]{{96, 64}};
  const EdgeSizes pad{2, 3, 4, 5};
  const auto layout = [&](Size content, Size bars) {
    return layout_grid_lane_scrollport(grid, items, outer, content, pad, bars).value();
  };
  const auto classic = layout({100, 60}, {12, 7});
  if (classic.lanes.grid_size != 88 || classic.lanes.stacking_extent != 53 ||
      classic.client.width != 96 || classic.client.height != 59 ||
      classic.scroll.width != 104 || classic.scroll.height != 70)
    throw std::runtime_error("vertical scrollbar should trigger horizontal overflow");
  const auto overlay = layout({100, 60}, {});
  const auto resized = layout({100, 64}, {12, 7});
  if (overlay.client.width != 108 || overlay.client.height != 66 || overlay.scroll.height != 70 ||
      resized.client.width != 108 || resized.client.height != 70 || resized.scroll.width != 108)
    throw std::runtime_error("overlay bars and subsequent layouts must not retain gutters");
  const Size flush[]{{100, 64}};
  const auto exact = layout_grid_lane_scrollport(grid, items, flush, {100, 64},
                                                {.right=3.2F, .left=1.1F}, {12, 7}).value();
  if (exact.client.width != exact.scroll.width || exact.client.height != 64)
    throw std::runtime_error("fractional padding on a flush margin box created a scrollbar");
}

void scrollbar_axes() {
  for (bool vertical : {false, true}) {
    const auto axis = vertical ? "writing-mode:vertical-rl;grid-template-columns:100px"
                               : "grid-template-rows:100px";
    const auto grid = parse_grid_template(std::string("display:grid-lanes;direction:rtl;") + axis,
                                          draft).value();
    const GridLaneItem items[]{{.stacking_size=120}};
    const Size outer[]{{120, 20}};
    const auto r = layout_grid_lane_scrollport(grid, items, outer, {100, 100}, {}, {8, 12}).value();
    if (r.lanes.columns != vertical || r.lanes.grid_size != 88 || r.lanes.stacking_extent != 92 ||
        r.boxes.size() != 1 || r.boxes[0].origin.x != -28 || r.boxes[0].origin.y != (vertical ? 68 : 0) ||
        r.scroll.width != 120 || r.scroll.height != 100)
      throw std::runtime_error("horizontal overflow must relayout the physical grid axis");
  }
}

void scrollbar_repack() {
  const auto grid = parse_grid_template("display:grid-lanes;grid-template-columns:repeat(auto-fill,50px)",
                                        draft).value();
  const GridLaneItem items[]{{.stacking_size=70}, {.stacking_size=70}};
  const Size outer[]{{48, 70}, {48, 70}};
  const auto r = layout_grid_lane_scrollport(grid, items, outer, {100, 60}, {}, {12, 7}).value();
  if (r.lanes.tracks.sizes.size() != 1 || r.client.width != 88 || r.client.height != 60 ||
      r.scroll.height != 140 || r.boxes.size() != 2 || r.boxes[1].origin.y != 70)
    throw std::runtime_error("auto-fill must repack after a gutter changes the repeat count");
  const auto inf = std::numeric_limits<float>::infinity();
  if (layout_grid_lane_scrollport(grid, items, {}, {}, {}, {}) ||
      layout_grid_lane_scrollport(grid, items, outer, {inf, 60}, {}, {}) ||
      layout_grid_lane_scrollport(grid, items, outer, {}, {.left=-1}, {}) ||
      layout_grid_lane_scrollport(grid, items, outer, {}, {}, {2, -1}))
    throw std::runtime_error("invalid scrollport dimensions");
  const Size mismatch[]{{48, 70}, {48, 71}};
  if (layout_grid_lane_scrollport(grid, items, mismatch, {100, 60}, {}, {}))
    throw std::runtime_error("inconsistent fixed stacking sizes");
}

void reversed() {
  const auto grid = parse_grid_template("display:grid-lanes;grid-template-rows:50px;"
                                         "direction:rtl;align-items:center", draft).value();
  const GridLaneItem items[]{{.stacking_size=150}};
  const auto result = layout_grid_lanes(grid, items, {.available=50, .stacking_extent=100}).value();
  const auto box = grid_lane_margin_box(grid, result, 0, {}, {150, 20}).value();
  if (box.origin.x != -50 || box.origin.y != 15)
    throw std::runtime_error("logical offset in RTL");
  const auto scroll = grid_lane_scroll_size(grid, result, EdgeSizes::all(10), {&box, 1});
  if (scroll.width != 170 || scroll.height != 70)
    throw std::runtime_error("RTL scroll extent and end padding");
  if (grid_lane_margin_box(grid, result, 1, {}, {}) ||
      grid_lane_containing_block(grid, {}, {}))
    throw std::runtime_error("malformed snapshot or missing area");
}
} // namespace

int main() {
  try {
    aligned();
    shared_containing_block();
    preserve_measured_size();
    margins_and_insets();
    placed_edges();
    signed_margins();
    reversed();
    scrollbar_feedback();
    scrollbar_axes();
    scrollbar_repack();
    flow_alignment();
    track_alignment();
    trailing_alignment();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
