#include "cgpui/ui/text_model.hpp"
#include "cgpui/ui/text_visual.hpp"

#include <cmath>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;
constexpr Rect frame{{11, 23}, {500, 160}};
bool near(float a, float b) { return std::abs(a - b) < .01F; }

// Controls have logical UTF-8 stops, even when adjoining characters could
// otherwise extend a grapheme. Removing the control can rejoin both sides.
bool seam(Text left, Text control, Text right) {
  const auto text = std::string(left).append(control).append(right);
  const auto after = left.size() + control.size();
  const auto m = measure_text(text, {}, 20, {1.5F});
  const auto& cols = m.grapheme_columns;
  CHECK(m.shape_run.text == text && cols.size() >= 3);
  CHECK(cols[0].byte_end == left.size() && cols[2].byte_start == after);
  CHECK(cols[1].byte_start == left.size() && cols[1].byte_end == after);
  CHECK(cols[1].advance == 0 && cols[1].device_advance == 0);
  CHECK(text_visual_ranges(m, 0, cols.size(), left.size(), after).empty());
  TextModel model(text);
  model.set_selection(0, 0);
  CHECK(model.move_cursor_next() && model.cursor() == left.size());
  CHECK(model.move_cursor_next() && model.cursor() == after);
  CHECK(model.move_cursor_next() && model.cursor() == cols[2].byte_end);
  CHECK(model.move_cursor_previous() && model.cursor() == after);
  CHECK(model.apply_edit_action(TextEditAction::extend_previous));
  CHECK(model.selected_text() == control && model.selection_head() == left.size());
  const auto joined = std::string(left).append(right);
  CHECK(model.delete_forward() && model.text() == joined);
  const auto merged = measure_text(joined);
  CHECK(!merged.grapheme_columns.empty() && model.cursor() == merged.grapheme_columns.front().byte_end);
  CHECK(model.undo() && model.text() == text && model.selected_text() == control);
  CHECK(model.selection_anchor() == after && model.selection_head() == left.size());
  CHECK(model.redo() && model.text() == joined);
  return true;
}

struct Cell { std::size_t index; bool rtl = false; };

// Expected order includes only visible cells. Do not assume controls have
// glyphs or that advances of different fonts, letters or brackets are equal.
bool line(const TextMeasurement& m, const TextWrapLine& row,
          std::initializer_list<Cell> order, Rect bounds = frame) {
  const auto first = row.column_start, end = row.column_end;
  float x = 0;
  for (const auto [index, rtl] : order) {
    CHECK(first <= index && index < end && index < m.grapheme_columns.size());
    const auto& c = m.grapheme_columns[index];
    CHECK(c.advance > 0);
    const auto caret = text_visual_caret_x(m, first, end, c.byte_start);
    CHECK(near(caret, rtl ? x + c.advance : x));
    const auto ranges = text_visual_ranges(m, first, end, c.byte_start, c.byte_end);
    CHECK(ranges.size() == 1 && near(ranges[0].x, x) && near(ranges[0].width, c.advance));
    const auto point = [&](float t) {
      return Point{bounds.origin.x + x + t * c.advance, bounds.origin.y + row.origin.y + row.size.height * .5F};
    };
    std::optional<std::size_t> column;
    const auto hit = hit_test_text_position(m, bounds, point(.2F), column);
    CHECK(hit.inside_bounds && column == c.byte_start);
    const auto drag = text_selection_drag_from_points(m, bounds, point(.2F), point(.8F));
    CHECK(hit.byte_offset == (rtl ? c.byte_end : c.byte_start));
    CHECK(drag.anchor_offset == hit.byte_offset && drag.head_offset == (rtl ? c.byte_start : c.byte_end));
    CHECK(drag.range.start == c.byte_start && drag.range.end == c.byte_end && !drag.range.collapsed);
    x += c.advance;
  }
  CHECK(near(x, row.size.width));
  return true;
}

bool directions(DpiScale scale) {
  const auto override_text = measure_text("A\u202e(B2)\u202cC", {}, 20, scale);
  const auto& c = override_text.grapheme_columns;
  CHECK(c.size() == 8);
  const auto layout = wrap_text_measurement(override_text, frame.size.width);
  CHECK(layout.lines.size() == 1);
  CHECK(line(override_text, layout.lines[0], {{0}, {5,true}, {4,true}, {3,true}, {2,true}, {7}}));
  const auto split = text_visual_ranges(override_text, 0, 8, 0, c[3].byte_end);
  CHECK(split.size() == 2 && near(split[0].x, 0) && near(split[0].width, c[0].advance));
  CHECK(near(split[1].x, c[0].advance + c[5].advance + c[4].advance));
  CHECK(near(split[1].width, c[3].advance + c[2].advance));

  const auto isolate = measure_text("A\u2067א(12)\u2069C", {}, 20, scale);
  const auto brackets = wrap_text_measurement(isolate, frame.size.width);
  CHECK(brackets.lines.size() == 1);
  CHECK(line(isolate, brackets.lines[0], {{0}, {6,true}, {4}, {5}, {3,true}, {2,true}, {8}}));
  // FSI must skip the Latin letters inside LRI when choosing its base.
  const auto nested = measure_text("A\u2068\u2066BC\u2069א\u2069D", {}, 20, scale);
  const auto groups = wrap_text_measurement(nested, frame.size.width);
  CHECK(groups.lines.size() == 1);
  return line(nested, groups.lines[0], {{0}, {6,true}, {3}, {4}, {8}});
}

bool wrapping() {
  // An oversized visible character must not acquire empty soft lines
  // on either side just because it has zero-width direction controls.
  auto narrow = measure_text("\u202eA\u202c", {}, 20);
  for (bool legacy : {false, true}) {
    if (legacy) narrow.grapheme_columns.clear();
    const auto single = wrap_text_measurement(narrow, 1);
    CHECK(single.lines.size() == 1 && single.lines[0].size.width > 1);
    CHECK(single.lines[0].byte_start == 0 && single.lines[0].byte_end == narrow.shape_run.text.size());
  }
  const auto two = measure_text("\u2067A\u2069\u2066B\u2069", {}, 20);
  const auto tiny = wrap_text_measurement(two, 1);
  CHECK(tiny.lines.size() == 2 && tiny.lines[0].size.width > 1 && tiny.lines[1].size.width > 1);
  CHECK(tiny.lines[0].byte_end == tiny.lines[1].byte_start && tiny.lines[1].byte_end == two.shape_run.text.size());
  // CRLF terminates the override, even when its PDF occurs in a later line.
  const auto hard = measure_text("A\u202eBC\r\nDE\u202cF", {}, 20);
  const auto paragraphs = wrap_text_measurement(hard, frame.size.width);
  CHECK(paragraphs.lines.size() == 2 && paragraphs.lines[0].break_kind == TextWrapBreakKind::hard);
  CHECK(line(hard, paragraphs.lines[0], {{0}, {3,true}, {2,true}}));
  CHECK(line(hard, paragraphs.lines[1], {{5}, {6}, {8}}));
  // A soft wrap preserves the override but reverses each line separately.
  const auto soft = measure_text("A\u202eBCBC\u202c", {}, 20);
  const auto& c = soft.grapheme_columns;
  CHECK(c.size() == 7);
  Rect box = frame;
  box.size.width = c[0].advance + c[2].advance + c[3].advance + .1F;
  const auto lines = wrap_text_measurement(soft, box.size.width);
  CHECK(lines.lines.size() == 2 && lines.lines[0].break_kind == TextWrapBreakKind::soft);
  CHECK(line(soft, lines.lines[0], {{0}, {3,true}, {2,true}}, box));
  return line(soft, lines.lines[1], {{5,true}, {4,true}}, box);
}
} // namespace

int main() {
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (Text control : {"\u061c", "\u200e", "\u200f", "\u202a", "\u202b", "\u202c",
                         "\u202d", "\u202e", "\u2066", "\u2067", "\u2068", "\u2069"}) {
      if (!seam("a", control, "X") || !seam("a\u200d", control, "\u0301X") ||
          !seam("a\u0301", control, "\u200dX")) {
        std::cerr << "control low byte=" << int(static_cast<unsigned char>(control.back()))
                  << " backend=" << static_cast<int>(backend) << '\n';
        return 1;
      }
    }
    for (float scale : {1.F, 1.5F, 2.F}) if (!directions({scale})) return 2;
    if (!wrapping()) return 3;
  }
  return 0;
}
