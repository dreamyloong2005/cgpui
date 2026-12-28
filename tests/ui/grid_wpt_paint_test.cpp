#include "grid_test_support.hpp"
#include "grid_wpt_boxes.hpp"

#include <iostream>

namespace {
using namespace cgpui;

std::string draw(const AnyElement& root) {
  (void)root->layout({});
  return grid_wpt::paint(grid_test::grid_node(root));
}

void overlap() {
  auto root = div().css_grid().grid_cols(2).grid_rows(1).size(60, 40).p(2)
      .bg(rgb(240, 128, 0))
      .child(div().col_start(2).row_start(1).z_index(1).bg(rgb(3, 4, 5)))
      .child(div().col_start(2).row_start(1).bg(rgb(255, 0, 0)))
      .child(div().grid_placement(parse_grid_placement("grid-area:1 / 2;order:-1").value())
          .size(16.25F, 9).bg(rgb(0, 255, 0))).build();
  const auto pixels = draw(root);
  if (pixels != "0 0 64 44 240 128 0 32 2 16.25 9 0 255 0 32 2 30 40 255 0 0 32 2 30 40 3 4 5")
    throw std::runtime_error("native paint position or stacking order: " + pixels);
  if (!draw(grid().size(5, 5).build()).empty()) throw std::runtime_error("empty paint");
}

std::string styled(Style style) {
  style.preferred_size = {10, 8};
  GridElement grid(GridTemplate::css(), {.base = style});
  (void)grid.layout({});
  return grid_wpt::paint(grid);
}

void border() {
  Style s;
  s.border_color = rgb(0, 1, 2);
  s.border_width = edges(2);
  const auto outline = styled(s);
  if (outline != "0 0 14 2 0 1 2 12 2 2 8 0 1 2 0 10 14 2 0 1 2 0 2 2 8 0 1 2")
    throw std::runtime_error("uniform outline: " + outline);
  s.background_color = rgb(40, 50, 60);
  if (styled(s) != "0 0 14 12 40 50 60 " + outline)
    throw std::runtime_error("solid fill and border");
  s.border_width = {.left = 3};
  if (styled(s) != "0 0 13 8 40 50 60 0 0 3 8 0 1 2")
    throw std::runtime_error("nonuniform border");
}

void content_background() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.css = "display:grid;grid:5px / 4px";
  r.boxes = {{"", {{"content_fill_r", 7}, {"content_fill_g", 8}, {"content_fill_b", 9},
      {"width", 20}, {"height", 12}, {"shift_x", 10}, {"shift_y", 11},
      {"border_left", 1}, {"border_right", 5}, {"border_top", 3}, {"border_bottom", 1},
      {"stroke_r", 50}, {"padding_left", 7}, {"padding_right", 3}, {"padding_top", 1},
      {"padding_bottom", 5}}}, {"", {{"fill_r", 255}}}};
  const auto p = layout(r, r.css);
  if (p != "18 15 20 12 7 8 9 10 11 36 3 50 0 0 41 14 5 18 50 0 0 "
           "10 32 36 1 50 0 0 10 14 1 18 50 0 0 18 15 4 5 255 0 0")
    throw std::runtime_error("incorrect Grid content fill or paint order: " + p);
  r.boxes.front().values["fill_r"] = 20;
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("accepted two native Grid root backgrounds");
}

void images() {
  using namespace grid_wpt;
  Request r;
  r.kind = "geometry";
  r.css = "grid-template-columns:50px 50px;grid-template-rows:40px";
  r.boxes = {{"", {{"width", 100}, {"height", 40}}},
             {"", {{"image_width", 10}, {"image_height", 5}, {"width", 20},
                   {"margin_left", 3}, {"padding_top", 2}, {"z", 1}}},
             {"", {{"image_width", 10}, {"image_height", 5}}}};
  const auto bounds = layout(r, r.css);
  if (bounds != "0 0 100 40 3 0 20 12 50 0 10 5 :"
                "0 0 0 0 0 0 0 0 0 0 0 3 2 0 0 0 0 0 0 0 0 0 0 0 ")
    throw std::runtime_error("image intrinsic ratio or box edges: " + bounds);
  r.kind = "reftest";
  auto& a = r.boxes[1].values;
  a.insert({{"image_r", 3}, {"image_g", 4}, {"image_b", 5}});
  r.boxes[2].values.insert({{"image_r", 6}, {"image_g", 7}, {"image_b", 8}});
  const auto pixels = layout(r, r.css);
  if (pixels != "50 0 10 5 6 7 8 3 2 20 10 3 4 5")
    throw std::runtime_error("native image content bounds or stacking: " + pixels);
  const auto reject = [](auto op) {
    try { op(); } catch (const std::runtime_error&) { return; }
    throw std::runtime_error("accepted an unverified image");
  };
  reject([] { (void)Images{}.color(ImagePaint{}); });
  auto& b = r.boxes[2].values;
  b["image_texels"] = 1;
  reject([&] { (void)layout(r, r.css); }); // ambiguous: both RGB and asset ID
  for (auto key : {"image_r", "image_g", "image_b"}) b.erase(key);
  if (layout(r, r.css) != "50 0 10 5 -1 2 0 3 2 20 10 3 4 5")
    throw std::runtime_error("native nonuniform image order or descriptor id");
  b["width"] = 20;
  reject([&] { (void)layout(r, r.css); });
  b.erase("width");
  a["image_width"] = 0;
  reject([&] { (void)layout(r, r.css); });
  a["image_width"] = 10;
  a["image_b"] = 256;
  reject([&] { (void)layout(r, r.css); });
  a.erase("image_b");
  reject([&] { (void)layout(r, r.css); });
  r.boxes.resize(2);
  a["image_canvas"] = 1;
  reject([&] { (void)layout(r, r.css); }); // ambiguous bitmap source
  a.erase("image_r");
  a.erase("image_g");
  if (!layout(r, r.css).empty()) throw std::runtime_error("blank canvas produced ink");
  auto measured = r;
  measured.kind = "resolved";
  measured.property = "grid-template-rows";
  measured.boxes[1] = {"aspect-ratio:auto 100 / 100",
                       {{"image_canvas", 1}, {"image_width", 100}, {"image_height", 100},
                        {"height_percent", 100}}};
  if (layout(measured, "display:grid;grid-template-rows:min-content") != "0px")
    throw std::runtime_error("cyclic canvas height did not resolve against zero");
  measured.boxes[1].values["image_canvas"] = 2;
  reject([&] { (void)layout(measured, measured.css); });
  r.boxes[1].values = {{"image_canvas", 1}, {"image_width", 5}, {"image_height", 10},
                       {"height", 40}, {"fill_r", 6}, {"fill_g", 7}, {"fill_b", 8}};
  if (auto actual = layout(r, r.css); actual != "0 0 20 40 6 7 8")
    throw std::runtime_error("canvas replaced background: " + actual);
  r.boxes.front().values["hidden"] = 1;
  r.boxes.front().values["width"] = 10;
  if (layout(r, r.css) != "0 0 10 40 6 7 8") throw std::runtime_error("clipped canvas background");
  a.erase("image_canvas");
  a.insert({{"image_r", 1}, {"image_g", 2}, {"image_b", 3}});
  reject([&] { (void)layout(r, r.css); });
  r.boxes.front().values["width"] = 20;
  if (layout(r, r.css) != "0 0 20 40 6 7 8 0 0 20 40 1 2 3")
    throw std::runtime_error("wholly contained image lost its native paint");
  r.boxes.front().values["height"] = 39;
  reject([&] { (void)layout(r, r.css); });
}

void unsupported() {
  const auto base = Style{}.with_background_color(rgb(1, 2, 3));
  for (auto s : {base.with_border_radius(BorderRadii::all(1)),
                 base.with_background_color({.a = 0.5F}),
                 base.with_opacity(0.5F),
                 base.with_transform(AffineTransform::translation(1, 2)),
                 base.with_box_shadow({.blur_radius = 3})}) {
    try {
      (void)styled(s);
    } catch (const std::runtime_error&) {
      continue;
    }
    throw std::runtime_error("unsupported native paint was silently approximated");
  }
}

void clips() {
  PaintList list;
  list.push_clip({{3, 4}, {10, 12}});
  list.push_clip({{6, 2}, {13, 9}});
  list.fill_rect({{2, 5}, {20, 12}}, rgb(1, 2, 3));
  list.fill_rect({{0, 0}, {4, 4}}, rgb(4, 5, 6));
  list.pop_clip();
  list.fill_rect({{4, 8}, {2, 14}}, rgb(7, 8, 9));
  if (grid_wpt::paint_commands(list, {}) != "6 5 7 6 1 2 3 4 8 2 8 7 8 9")
    throw std::runtime_error("nested rectangular clip");
  Style stroke;
  stroke.border_color = rgb(0, 1, 2);
  stroke.border_width = edges(2);
  stroke.preferred_size = {10, 8};
  GridElement grid(GridTemplate::css(), {.base = stroke});
  (void)grid.layout({});
  PaintList outline;
  outline.push_clip({{5, 4}, {10, 10}});
  grid.paint(outline);
  outline.pop_clip();
  if (grid_wpt::paint_commands(outline, {}) != "12 4 2 6 0 1 2 5 10 9 2 0 1 2")
    throw std::runtime_error("a scroll clip intersects each square border edge independently");
  auto base = Style{}.with_background_color(rgb(1, 2, 3)).with_overflow(Overflow::hidden);
  if (styled(base) != "0 0 10 8 1 2 3") throw std::runtime_error("overflow:hidden dropped fill");
  try { (void)styled(base.with_border_radius(BorderRadii::all(1))); }
  catch (const std::runtime_error&) { return; }
  throw std::runtime_error("unsupported clipped paint");
}

void block_host() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.css = "display:grid;grid-template-columns:5px 12px;grid-template-rows:8px";
  r.boxes = {{"", {{"width", 17}, {"height", 8}}},
             {"grid-column:2", {{"padding_left", 3}, {"padding_top", 2}, {"block_anchor", 1},
                                {"child_count", 1}}},
             {"grid-column:1 / 2", {{"absolute", 1}, {"width_percent", 100}, {"height", 4},
                                {"fill_r", 1}, {"fill_g", 2}, {"fill_b", 3}}}};
  // The descendant is sized by column 1 but anchored inside column 2.
  if (layout(r, r.css) != "8 2 5 4 1 2 3") throw std::runtime_error("static block anchor");
  r.boxes[2].values["left"] = 0;
  if (layout(r, r.css) != "0 2 5 4 1 2 3") throw std::runtime_error("explicit block inset");
  r.boxes.resize(2);
  auto& host = r.boxes[1].values;
  host.erase("block_anchor");
  host.erase("child_count");
  host.insert({{"max_content", 15}, {"min_content", 15}, {"line_height", 4},
               {"block_r", 3}, {"block_g", 2}, {"block_b", 1}});
  if (layout(r, r.css) != "8 2 15 4 3 2 1") throw std::runtime_error("fixed block content");
}

void ahem_words() {
  using namespace grid_wpt;
  std::vector<Rect> lines{{{0, 0}, {10, 10}}, {{20, 0}, {10, 10}}, {{0, 10}, {15, 10}}};
  align_rtl_lines(lines, false, 40);
  if (lines[0].origin.x != 10 || lines[1].origin.x != 30 || lines[2].origin.x != 25)
    throw std::runtime_error("incorrect right alignment of independent Latin lines");
  Box b{"", {{"word_0", 10}, {"word_1", 20}, {"word_2", 10}, {"line_height", 10},
             {"space_width", 10}, {"min_content", 20}, {"max_content", 60},
             {"glyph_r", 1}, {"glyph_g", 2}, {"glyph_b", 3}}};
  Request r;
  r.kind = "reftest";
  r.css = "display:grid;grid-template-columns:40px;grid-template-rows:40px";
  r.boxes = {{"", {{"width", 40}, {"height", 40}}}, b};
  if (auto actual = layout(r, r.css); actual != "0 0 10 10 1 2 3 20 0 20 10 1 2 3 0 10 10 10 1 2 3")
    throw std::runtime_error("horizontal Ahem words: " + actual);
  r.boxes[1].values["vertical"] = 1;
  r.boxes[1].css = "writing-mode:vertical-lr";
  if (auto actual = layout(r, r.css); actual != "0 0 10 10 1 2 3 0 20 10 20 1 2 3 10 0 10 10 1 2 3")
    throw std::runtime_error("vertical Ahem words: " + actual);
  r.boxes[1].values["break_all"] = 1;
  r.boxes[1].values["word_1"] = 10;
  if (auto actual = layout(r, r.css); actual != "0 0 10 10 1 2 3 0 10 10 10 1 2 3 0 20 10 10 1 2 3")
    throw std::runtime_error("Ahem break-all advances: " + actual);
}

void lane_paint() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.context.profile = GridCssProfile::lanes;
  r.css = "grid-template-columns:20px 1fr;gap:2px";
  r.boxes = {{"", {{"width", 50}, {"padding_left", 4}, {"lane_tolerance", 0}}},
             {"", {{"height", 12}, {"fill_r", 1}}},
             {"", {{"height", 8}, {"fill_r", 2}}},
             {"", {{"height", 4}, {"fill_r", 3}, {"width_percent", 50}}}};
  const auto pixels = layout(r, r.css);
  if (pixels != "4 0 20 12 1 0 0 26 0 28 8 2 0 0 26 10 14 4 3 0 0")
    throw std::runtime_error("native lane sizing and stacking: " + pixels);
  r.property = "lane-frame";
  if (layout(r, r.css) != "54 14 : " + pixels)
    throw std::runtime_error("lane frame omitted padding or natural stacking size");
  r.property.clear();
  r.boxes.front().values["lane_tolerance"] = 4;
  if (!layout(r, r.css).ends_with("4 14 10 4 3 0 0"))
    throw std::runtime_error("lane threshold");
  r.kind = "geometry";
  r.boxes.front().values["min_height"] = 50;
  if (!layout(r, r.css).starts_with("0 0 54 50 4 0 20 12 26 0 28 8 4 14 10 4 :"))
    throw std::runtime_error("lane geometry snapshot and minimum stacking size");
  r.boxes.front().values.erase("min_height");
  r.kind = "reftest";
  r.context.profile = GridCssProfile::grid;
  r.boxes.resize(2);
  r.boxes[1].values.insert({{"translate_x", 10}, {"translate_y", -3}, {"stack_level_zero", 1}});
  if (layout(r, r.css) != "14 -3 20 12 1 0 0")
    throw std::runtime_error("translated reference Grid leaf");
  r.kind = "geometry";
  r.context.profile = GridCssProfile::lanes;
  r.css = "grid-template-columns:25px;writing-mode:vertical-rl";
  r.boxes = {{"", {{"width", 30}, {"height", 40}}},
             {"", {{"margin_top", 5}, {"margin_bottom", 5}, {"width", 10}}}};
  if (!layout(r, r.css).starts_with("0 0 30 40 20 5 10 15 :"))
    throw std::runtime_error("vertical lane margin and physical origin");
}

void glyph_coverage() {
  using namespace grid_wpt;
  std::string alpha = "abcdef";
  clip_mask({{2, 3}, {3, 2}}, alpha, {{3, 2}, {2, 2}});
  if (alpha != std::string("\0bc\0\0\0", 6)) throw std::runtime_error("incorrect glyph clip");
  alpha = "abcdef";
  clip_mask({{2, 3}, {3, 2}}, alpha, {{3.25F, 3.75F}, {0.5F, 1}});
  if (alpha != std::string("\0b\0\0e\0", 6)) throw std::runtime_error("fractional glyph scissor");
  Request r;
  r.kind = "reftest";
  r.css = "display:grid;grid-template-columns:64px";
  r.boxes = {{"", {{"width", 64}}}, {"", {{"paint_label", 1}, {"text_em", 20},
      {"text_char_0", 88}, {"text_char_1", 32}, {"text_char_2", 88}, {"ink_g", 80}}}};
  const auto mask = layout(r, r.css);
  const auto second = mask.find(" G ");
  if (!mask.starts_with("G 58 1 ") || second == std::string::npos ||
      !mask.substr(second).starts_with(" G 58 1 ") || mask.find(" 0 80 0 ") == std::string::npos)
    throw std::runtime_error("missing repeated native glyph or color");
  r.boxes[1].values["text_char_2"] = 89;
  if (layout(r, r.css) == mask) throw std::runtime_error("native glyph substitution lost");
}

void nonbreaking_space() {
  using namespace grid_wpt;
  Request request;
  request.kind = "reftest";
  Box space{"", {{"text_char_0", 160}, {"text_em", 16}}};
  for (auto family : {"Courier New", "Noto Sans SC", ""}) {
    space.default_family = family;
    auto line = measured_label(request, space);
    const auto size = line->layout({}).size;
    const auto expected = measure_text("\xC2\xA0", {.family=family}, 16).logical_size;
    if (size.width != expected.width || size.height != expected.height)
      throw std::runtime_error("NBSP measured with a different family");
    PaintList list;
    line->paint(list);
    if (!list.commands().empty()) throw std::runtime_error("NBSP produced ink");
  }
}

void standalone_tracks() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.context.profile = GridCssProfile::lanes;
  r.css = "display:grid-lanes;inline-size:min-content";
  r.boxes = {{"", {{"lane_intrinsic", 1}, {"height", 80}, {"fill_r", 0}, {"fill_g", 128}}},
             {"", {{"height", 60}, {"child_count", 1}}},
             {"writing-mode:vertical-lr", {{"vertical", 1}, {"word_0", 20}, {"word_1", 20},
                {"word_2", 20}, {"min_content", 20}, {"max_content", 100},
                {"line_height", 20}, {"space_width", 20}}}};
  r.boxes[1].tracks = "display:grid;grid-template-columns:subgrid;grid-template-rows:repeat(3,1fr)";
  if (const auto p = layout(r, r.css); p != "0 0 60 80 0 128 0")
    throw std::runtime_error("standalone track did not constrain vertical text: " + p);
  r.boxes[1].values["height"] = 180;
  if (const auto p = layout(r, r.css); p != "0 0 40 80 0 128 0")
    throw std::runtime_error("standalone track resize did not rewrap text: " + p);
}

void empty_editing_host() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.property = "lane-frame";
  r.css = "display:grid";
  r.boxes = {{"", {{"width", 64}, {"fill_r", 1}, {"empty_editable", 0}}}};
  if (layout(r, r.css) != "64 0 : ") throw std::runtime_error("non-editable empty host");
  r.boxes.front().values["empty_editable"] = 1;
  const auto painted = layout(r, r.css);
  if (painted.find(" : 0 0 64 ") == std::string::npos)
    throw std::runtime_error("missing empty editing line: " + painted);
  r.context.profile = GridCssProfile::lanes;
  if (layout(r, "display:grid-lanes") != painted)
    throw std::runtime_error("editing line lost in lane layout");
}

void painted_margins() {
  using namespace grid_wpt;
  Style margins;
  margins.margin = {.top=5, .right=8, .bottom=3, .left=4};
  margins.background_color = rgb(1, 2, 3);
  if (styled(margins) != "4 5 10 8 1 2 3")
    throw std::runtime_error("a directly measured CSS Grid must exclude its outer margins");
  Request r;
  r.kind = "reftest";
  r.css = "display:grid;grid-template-columns:80px;grid-template-rows:40px";
  r.boxes = {{"", {{"width", 80}, {"height", 40}}},
             {"", {{"margin_left", 3}, {"margin_right", 7}, {"margin_top", 4},
                   {"margin_bottom", 8}, {"fill_r", 5}}}};
  if (auto data = layout(r, r.css); data != "3 4 70 28 5 0 0")
    throw std::runtime_error("paint crossed the grid item's margin: " + data);
  r.boxes[1] = {"margin-left:25%;margin-right:10%", {{"fill_r", 9}}};
  if (auto data = layout(r, r.css); data != "20 0 52 40 9 0 0")
    throw std::runtime_error("percentage margins did not use the assigned track: " + data);
  r.boxes[1] = {"", {{"margin_left", -5}, {"margin_top", -3}, {"fill_r", 1}}};
  if (auto data = layout(r, r.css); data != "-5 -3 85 43 1 0 0")
    throw std::runtime_error("negative margins should extend the border box: " + data);
}

void intrinsic_visual_units() {
  using namespace grid_wpt;
  Request input;
  input.kind = "reftest";
  input.context.em = 15;
  input.boxes = {{"", {{"lane_native_ch", 1}}}, {"", {{"lane_ch_height", 3},
      {"vertical", 1}, {"monospace", 1}, {"text_em", 15}}}};
  const auto child = lane_units(input);
  if (!(child.context.ch > 0) || child.boxes[1].get("height") != child.context.ch * 3 ||
      child.boxes[1].values.contains("width") || child.boxes[0].values.contains("lane_native_ch"))
    throw std::runtime_error("incorrect vertical ch used in native paint");
  Box label{"", {{"vertical", 1}, {"max_content", 30}, {"min_content", 10},
      {"word_0", 10}, {"word_1", 10}, {"line_height", 15}, {"space_width", 10}}};
  if (lane_vertical_block(label, 29) != 30 || lane_vertical_block(label, 30) != 15)
    throw std::runtime_error("vertical text did not wrap at the assigned inline extent");
  label.values["paint_label"] = 1;
  const auto column = vertical_lane_contribution(label, {}, true, 2, 3);
  if (column.min_content != 17 || column.max_content != 17 || column.stacking_size != 33)
    throw std::runtime_error("orthogonal column contribution used the wrong axis");
  input.boxes[1].values["height"] = 1;
  try { (void)lane_units(input); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("accepted duplicate native and externally measured heights");
}

void repeat_resize_and_scroll() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.context.profile = GridCssProfile::lanes;
  r.css = "display:inline-grid-lanes;grid-template-columns:repeat(auto-fill,40px)";
  r.property = "lane-repeat";
  r.boxes = {{"", {{"initial_basis", 0}, {"basis", 160}, {"min_width_percent", 60},
                   {"height", 35}, {"fill_r", 3}}}};
  if (layout(r, r.css) != "0 0 40 35 3 0 0 | 0 0 120 35 3 0 0")
    throw std::runtime_error("auto-repeat did not refresh on parent resize");
  r.css = "display:grid-lanes;grid-template-rows:repeat(auto-fill,100px)";
  r.property = "lane-page-scroll";
  r.context.viewport_height = 510;
  r.context.viewport_width = 600;
  r.boxes = {{"", {{"body_margin", 6},
                   {"width", 120}, {"height", 750}, {"lane_rows", 1}, {"fill_r", 3}}},
             {"", {{"width", 12}, {"height", 800}, {"fill_r", 0}, {"fill_g", 0}, {"fill_b", 2}}}};
  const auto paint = layout(r, r.css);
  if (paint != "296 | 6 -290 120 750 3 0 0 6 -290 12 800 0 0 2")
    throw std::runtime_error("bottom scroll omitted visible overflow: " + paint);
}

void resize_canvas() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.property = "lane-canvas";
  r.boxes = {{"", {{"initial_height", 80}, {"final_height", 40}, {"available_width", 440},
                   {"fill_r", 12}, {"fill_b", 44}}},
             {"height:100%;aspect-ratio:auto 90 / 30",
              {{"image_canvas", 1}, {"image_width", 90}, {"image_height", 30}}}};
  for (const bool lanes : {false, true}) {
    r.context.profile = lanes ? GridCssProfile::lanes : GridCssProfile::non_lanes;
    for (const bool rows : {false, true}) {
      if (!lanes && !rows) continue;
      r.boxes[0].values["lane_rows"] = rows;
      const std::string display = lanes ? "inline-grid-lanes" : "inline-grid";
      r.css = "display:" + display + ";inline-size:min-content;grid-template-" +
              (rows ? "rows:auto" : "columns:auto");
      const auto paint = layout(r, r.css);
      if (paint != "0 0 240 80 12 0 44 | 0 0 120 40 12 0 44")
        throw std::runtime_error("stale canvas min-content size: " + paint);
    }
  }
}

void growing_flex_label() {
  grid_wpt::Box word{"", {{"text_em", 16}, {"monospace", 1}, {"text_char_0", 'A'}}};
  grid_wpt::measure_paint_label(word);
  const float advance = word.get("max_content");
  if (!(advance > 0)) throw std::runtime_error("missing native word advance");
  word.values["flex_available_width"] = advance;
  grid_wpt::measure_paint_label(word);
  word.values["flex_available_width"] = advance / 2;
  try { grid_wpt::measure_paint_label(word); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("accepted a shrinking flex reference word");
}

void decorated_block_baseline() {
  using namespace grid_wpt;
  Box block{"", {{"baseline_run_em", 10}, {"underline_em", 8}, {"empty_width", 12},
                 {"empty_height", 6}, {"padding_top", 2}, {"run_margin", 4}}};
  SubgridBaselineRun run(block);
  const auto size = run.layout({}).size;
  if (size.width != 24 || size.height != 18 || run.grid_baseline(size, {}, false, false) != 16 ||
      run.grid_baseline(size, {}, true, false) != 16 || run.grid_baseline(size, {}, false, true))
    throw std::runtime_error("empty block supplied an unexpected inline baseline");
}

void first_line_indent_and_accent_runs() {
  using namespace grid_wpt;
  Box text{"", {{"first_indent", 5}, {"word_0", 10}, {"word_1", 10}, {"line_height", 10},
                {"space_width", 10}, {"glyph_r", 1}}};
  WordLayout words;
  words.wrap(text, 30);
  if (words.lines != 2 || words.runs.at(0).origin.x != 5 || words.runs.at(1).origin.x != 0)
    throw std::runtime_error("indent must only displace the first line");
  text.values.erase("word_1");
  text.values["word_0"] = 20;
  text.values["vertical"] = 1;
  text.values["ahem_accent"] = 2;
  words.wrap(text, 30);
  const auto& rect = words.runs.at(0);
  if (rect.origin.x != 2 || rect.origin.y != 5 || rect.size.width != 8 || rect.size.height != 20)
    throw std::runtime_error("Ahem accent run loses its upright gap or full advance");
  text.values.erase("ahem_accent");
  text.values["ahem_descender"] = text.values["vertical_rl"] = 1;
  text.values["word_0"] = 10;
  words.wrap(text, 30);
  words.place(text, 10, 30);
  if (words.runs.at(0).origin.x != 0 || words.runs[0].size.width != 2 || words.used != 15)
    throw std::runtime_error("sideways Ahem p must retain its blank ascent");
  Box pair{"", {{"word_0", 10}, {"word_1", 10}, {"line_height", 10},
                {"space_width", 10}, {"glyph_r", 1}, {"inline_end_margin", -1}}};
  words.wrap(pair, 29);
  if (words.lines != 1 || words.used != 29 || words.runs.at(1).size.width != 10)
    throw std::runtime_error("negative inline margin changed ink or wrap");
  words.wrap(pair, 28);
  if (words.lines != 2 || words.used != 9) throw std::runtime_error("negative margin did not wrap");
}

void external_frame() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.css = "display:grid;grid-template-columns:5px 12px";
  r.boxes = {{"", {{"width", 17}, {"height", 8}, {"shift_x", 50}, {"shift_y", 60}}},
             {"grid-column:2", {{"absolute", 1}, {"right", 0}, {"top", 5},
                     {"width", 15}, {"height", 8}, {"fill_r", 1}, {"fill_g", 2}, {"fill_b", 3},
                     {"cb_x", -25}, {"cb_y", -10}, {"cb_width", 100}, {"cb_height", 60}}}};
  // Relative to the outer block padding edge, not to grid-column:2.
  if (layout(r, r.css) != "110 55 15 8 1 2 3")
    throw std::runtime_error("external containing block bounds");
  r.boxes[1].values.erase("cb_y");
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("accepted a partial external containing block");
}
} // namespace

int main() {
  try {
    overlap();
    clips();
    border();
    content_background();
    images();
    block_host();
    ahem_words();
    first_line_indent_and_accent_runs();
    decorated_block_baseline();
    lane_paint();
    standalone_tracks();
    nonbreaking_space();
    glyph_coverage();
    growing_flex_label();
    intrinsic_visual_units();
    resize_canvas();
    repeat_resize_and_scroll();
    external_frame();
    painted_margins();
    empty_editing_host();
    unsupported();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
