#include "grid_wpt_values.hpp"

#include <iostream>
#include <stdexcept>

namespace {
void measured_vertical_line() {
  using namespace grid_wpt;
  Request query{"font-line-metrics", "", "", "M"};
  query.context.em = 20;
  query.boxes = {{}};
  std::istringstream in(evaluate(query));
  float advance, line_height, baseline;
  const auto expected = cgpui::measure_text("M", {}, 20);
  if (!(in >> advance >> line_height >> baseline) || advance != expected.logical_size.width ||
      line_height != expected.line_metrics.line_height || baseline != expected.line_metrics.baseline)
    throw std::runtime_error("missing independent line metrics");
  const auto text = measured_label(Request{"geometry"}, Box{"", {{"vertical", 1}, {"text_em", 20},
      {"line_height", 24}, {"text_char_0", 'M'}, {"text_char_1", 0}, {"text_char_2", 'M'}}});
  const auto& item = dynamic_cast<const cgpui::GridIntrinsicMeasurement&>(*text);
  for (bool last : {false, true}) {
    const auto size = text->layout({}).size;
    const auto x = item.grid_alignment_baseline(size, {}, last, true, cgpui::GridBaselineKind::alphabetic);
    if (!x || *x != (last ? 36.F : 12.F) - (baseline - line_height / 2))
      throw std::runtime_error("vertical font ascent must not be inferred from the width of a space");
  }
}
} // namespace

int main() {
  using namespace grid_wpt;
  try {
    measured_vertical_line();
    cgpui::Rect bounds{{3, -15}, {3, 2}};
    std::string mask = "abcdef";
    rotate_mask(bounds, mask);
    if (mask != "daebfc" || bounds.origin.x != 13 || bounds.origin.y != 3 ||
        bounds.size.width != 2 || bounds.size.height != 3)
      throw std::runtime_error("wrong vertical glyph rotation or bearing");

    Request r;
    r.kind = "reftest";
    r.css = "display:grid;grid:20px / 60px";
    r.boxes = {{"", {{"width", 60}, {"height", 20}}},
               {"writing-mode:vertical-rl", {{"glyph_r", 1}, {"vertical", 1}, {"vertical_rl", 1},
                  {"word_0", 20}, {"word_1", 10}, {"min_content", 20}, {"max_content", 40},
                  {"space_width", 10}, {"line_height", 10}}}};
    if (const auto p = layout(r, r.css); p != "50 0 10 20 1 0 0 40 0 10 10 1 0 0")
      throw std::runtime_error("vertical-rl Ahem text not aligned to right content edge: " + p);
    r.boxes[1].css = "writing-mode:vertical-lr";
    r.boxes[1].values["vertical_rl"] = 0;
    if (const auto p = layout(r, r.css); p != "0 0 10 20 1 0 0 10 0 10 10 1 0 0")
      throw std::runtime_error("wrong vertical-lr Ahem text progression: " + p);

    // U+00C9 has the same advance as X, but no ink below the baseline.
    r.boxes[1] = {"", {{"glyph_r", 1}, {"ahem_accent", 1}, {"word_0", 10},
                      {"min_content", 10}, {"max_content", 10},
                      {"space_width", 10}, {"line_height", 10}}};
    if (const auto p = layout(r, r.css); p != "0 0 10 8 1 0 0")
      throw std::runtime_error("wrong Ahem accent descent: " + p);
    r.boxes[1].css = "writing-mode:vertical-lr";
    r.boxes[1].values["vertical"] = 1;
    r.boxes[1].values["sideways"] = 1;
    if (const auto p = layout(r, r.css); p != "2 0 8 10 1 0 0")
      throw std::runtime_error("wrong vertical-lr Ahem accent: " + p);
    r.boxes[1].css = "writing-mode:vertical-rl";
    r.boxes[1].values["vertical_rl"] = 1;
    if (const auto p = layout(r, r.css); p != "52 0 8 10 1 0 0")
      throw std::runtime_error("wrong vertical-rl Ahem accent: " + p);

    // One asymmetric Latin glyph. Relative to an equal line-height its
    // rotated upload must agree pixel for pixel with the horizontal glyph.
    r.css = "display:grid;grid:60px / 60px";
    r.boxes.front().values["height"] = 60;
    r.boxes[1] = {"", {{"paint_label", 1}, {"text_em", 16}, {"line_height", 24},
                       {"text_char_0", 70}, {"ink_g", 60}}};
    const auto glyph = [&]() {
      std::istringstream in(layout(r, r.css));
      std::string tag, word;
      int n = 0, red = 0, green = 0, blue = 0;
      cgpui::Rect q;
      if (!(in >> tag >> word >> n >> q.origin.x >> q.origin.y >> q.size.width >> q.size.height
              >> red >> green >> blue) || tag != "G" || word != "46" || n != 1 || green != 60)
        throw std::runtime_error("lost sideways glyph");
      return std::pair{q, decode(in)};
    };
    auto [horizontal, alpha] = glyph();
    r.boxes[1].css = "writing-mode:vertical-lr";
    r.boxes[1].values["vertical"] = 1;
    const auto [vertical, rotated] = glyph();
    rotate_mask(horizontal, alpha);
    if (vertical.size.width != horizontal.size.width || vertical.size.height != horizontal.size.height ||
        vertical.origin.x != horizontal.origin.x + 24 || vertical.origin.y != horizontal.origin.y ||
        rotated != alpha)
      throw std::runtime_error("sideways glyph altered original coverage or positioning");
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
