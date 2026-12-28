#include "text_selection_paint_geometry.hpp"
#include "text_composition_paint.hpp"
#include "cgpui/ui/text_rich_text_hit_testing.hpp"

#include <cmath>
#include <iostream>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
constexpr Rect box{{11, 23}, {500, 50}};
constexpr std::string_view sample = "abאבcd";
bool near(float a, float b) { return std::abs(a - b) < .01F; }

bool order(std::string_view text, std::initializer_list<int> visual, DpiScale scale) {
  auto m = measure_text(text, {}, 20, scale);
  const auto& run = m.shape_run;
  const auto layout = wrap_text_measurement(m, 500);
  const auto raw = text_glyph_paint_metadata(run, box.origin);
  const auto wrapped = text_glyph_paint_metadata(run, layout.lines, box.origin);
  PaintList list;
  list.set_scale(scale);
  list.fill_text(box, {}, text, {}, 20);
  const auto& painted = list.commands().back().text.glyphs;
  CHECK(m.grapheme_columns.size() == visual.size());
  float x = box.origin.x;
  for (const int i : visual) {
    const auto& c = m.grapheme_columns[i];
    float pen = x;
    for (auto j = c.glyph_start; j < c.glyph_end; ++j) {
      const auto& g = run.glyphs[j];
      for (const auto* v : {&raw, &wrapped, &painted}) {
        CHECK(v->size() == run.glyphs.size());
        const auto& p = (*v)[j];
        CHECK(p.key.glyph_index == j && p.key.byte_offset == g.byte_offset);
        CHECK(near(p.origin.x, pen + g.offset.x));
        CHECK(near(p.device_origin.x, p.origin.x * scale.value));
      }
      pen += g.advance;
    }
    x += c.advance;
  }
  return true;
}

bool edit(DpiScale scale) {
  const auto m = measure_text(sample, {}, 20, scale);
  const auto& c = m.grapheme_columns;
  CHECK(c.size() == 6);
  const float b = box.origin.x + c[0].advance;
  const float bet = b + c[1].advance, alef = bet + c[3].advance;
  auto hit = [&](float x) { return hit_test_text_position(m, box, {x, 25}).byte_offset; };
  CHECK(hit(bet + .2F * c[3].advance) == 6);
  CHECK(hit(bet + .8F * c[3].advance) == 4);
  CHECK(hit(alef + .2F * c[2].advance) == 4);
  CHECK(hit(alef + .8F * c[2].advance) == 2);
  CHECK(near(text_caret_rect(box, sample, {}, 20, scale, 4).origin.x, alef));
  const RichTextRun runs[]{{1, 4, {.decorations = RichTextDecoration::underline, .link_id = RichTextLinkId{7}}}};
  const auto link = rich_text_link_at_point(runs, m, box, {alef + c[2].advance * .2F, 26});
  CHECK(link && link->text_hit.byte_offset == 4 && link->link_hit.link_id.value == 7);
  CHECK(!rich_text_link_at_point(runs, m, box, {bet + c[3].advance * .8F, 26}));
  const auto layout = wrap_text_measurement(m, box.size.width);
  const auto rects = text_range_line_rects(box, m, layout, 1, 4);
  CHECK(rects.size() == 2);
  CHECK(near(rects[0].rect.origin.x, b) && near(rects[0].rect.size.width, c[1].advance));
  CHECK(near(rects[1].rect.origin.x, alef) && near(rects[1].rect.size.width, c[2].advance));
  CHECK(text_range_line_rects(box, m, layout, 1, 6).size() == 1);
  PaintList list;
  list.set_scale(scale);
  paint_text_selection_ranges(list, box, {}, sample, {}, 20, scale, {1, 4, false});
  CHECK(list.commands().size() == 2);
  list.fill_rich_text(box, {}, sample, runs, {}, {}, 20);
  CHECK(list.commands().size() == 5);
  for (int i = 0; i != 2; ++i) {
    const auto& stroke = list.commands()[i + 2].solid_rect.rect;
    CHECK(near(stroke.origin.x, rects[i].rect.origin.x) && near(stroke.size.width, rects[i].rect.size.width));
  }
  // The same logical clause can have two separated underlines.
  TextModel model;
  model.set_composition({.text = std::string(sample), .caret_begin = 1, .caret_end = 4,
                         .clauses = {{1, 3, ImeClauseStyle::selected_converted}}});
  list.clear();
  list.set_scale(scale);
  paint_text_composition(list, box, {}, model, {}, 20);
  CHECK(list.commands().size() == 6);
  for (int i = 0; i != 2; ++i) {
    const auto& selection = list.commands()[i].text_selection;
    const auto& stroke = list.commands()[i + 3].solid_rect.rect;
    CHECK(near(selection.rect.origin.x, rects[i].rect.origin.x));
    CHECK(near(stroke.origin.x, rects[i].rect.origin.x));
    CHECK(near(stroke.size.width + 1 / scale.value, rects[i].rect.size.width));
  }
  CHECK(near(list.commands().back().text_caret.rect.origin.x, alef));
  return true;
}

bool edges() {
  constexpr std::string_view word = "אבג";
  const auto m = measure_text(word, {}, 20);
  CHECK(hit_test_text_position(m, box, {0, 30}).byte_offset == word.size());
  CHECK(hit_test_text_position(m, box, {600, 30}).byte_offset == 0);
  CHECK(near(text_caret_rect(box, word, {}, 20, {}, 0).origin.x, box.origin.x + m.logical_size.width));
  CHECK(near(text_caret_rect(box, word, {}, 20, {}, word.size()).origin.x, box.origin.x));
  return true;
}

bool bracket_links(DpiScale scale) {
  // The logical closing bracket is the leftmost glyph. Its two halves
  // lead to different insertion points but to the same link.
  constexpr std::string_view label = "א(12)";
  const RichTextRun runs[]{{5, 6, {.link_id = RichTextLinkId{8}, .font_weight = font_weight_bold}}};
  const auto m = measure_rich_text(label, runs, {}, 20, scale);
  CHECK(m.grapheme_columns.size() == 5);
  const auto width = m.grapheme_columns.back().advance;
  const auto hit = [&](float t) {
    return rich_text_link_at_point(runs, m, box, {box.origin.x + t * width, box.origin.y + 4});
  };
  const auto left = hit(.2F), right = hit(.8F);
  CHECK(left && right && left->link_hit.link_id.value == 8 && right->link_hit.link_id.value == 8);
  CHECK(left->text_hit.byte_offset == 6 && right->text_hit.byte_offset == 5);
  CHECK(!hit(1.1F));
  return true;
}

bool vertical_link() {
  const Rect frame{{0, 0}, {200, 160}};
  const auto m = measure_text("A\nB", {}, 20);
  const RichTextRun link[]{{2, 3, {.link_id = RichTextLinkId{9}}}};
  CHECK(rich_text_link_at_point(link, m, frame, {2, m.line_metrics.line_height + 1}));
  CHECK(!rich_text_link_at_point(link, m, frame, {2, 130}));
  CHECK(hit_test_text_position(m, frame, {1, 130}).byte_offset == 2);
  const RichTextRun single[]{{0, 1, {.link_id = RichTextLinkId{9}}}};
  CHECK(!rich_text_link_at_point(single, measure_text("A", {}, 20), frame, {2, 130}));
  return true;
}
} // namespace

int main() {
  int errors = 0;
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    errors += !edges();
    errors += !vertical_link();
    for (float dpi : {1.F, 1.5F, 2.F}) {
      errors += !order(sample, {0, 1, 3, 2, 4, 5}, {dpi});
      errors += !order("aאב12גדb", {0, 6, 5, 3, 4, 2, 1, 7}, {dpi});
      errors += !order("א(12)", {4, 2, 3, 1, 0}, {dpi});
      errors += !order("א(בa)ג", {0, 1, 2, 3, 4, 5}, {dpi});
      errors += !bracket_links({dpi});
      errors += !edit({dpi});
    }
  }
  return errors ? 1 : 0;
}
