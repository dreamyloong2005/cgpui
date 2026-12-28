#include "cgpui/ui/text_composition_layout.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/text_model.hpp"

#include <cmath>
#include <iostream>
#include <string>

namespace {
using namespace cgpui;
using Kind = PaintCommandKind;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool close_to(float a, float b) { return std::abs(a - b) < .01F; }

TextCompositionLayout snapshot(DpiScale scale, bool visible) {
  TextModel model("AoldZ");
  model.set_selection(4, 1);
  model.set_composition({.text = "1234", .caret_begin = 1, .caret_end = 3, .caret_visible = visible,
                         .clauses = {{0, 2, ImeClauseStyle::converted},
                                     {2, 2, ImeClauseStyle::selected_converted}}});
  // Only the offscreen context establishes RTL. None of these strings
  // or the model survives until the first paint.
  std::string prefix = std::string(200, 'x') + "\u202e";
  std::string suffix = "\u202c" + std::string(200, 'y');
  TextCompositionLayout layout(model, {}, 20, scale, 0, prefix, suffix);
  model.cancel_composition();
  return layout;
}

bool directional(DpiScale scale, bool visible) {
  const auto draft = snapshot(scale, visible);
  PaintList list;
  list.set_scale(scale);
  TextMeasurementCache cache;
  list.set_text_measurement_cache(&cache);
  for (const Point origin : {Point{5, 12}, Point{-16, 30}}) {
    const auto first = list.commands().size();
    // The paint bounds do not override the snapshot's no-wrap policy.
    draft.paint(list, {origin, {1, 1}}, {});
    const auto cmds = list.commands().subspan(first);
    CHECK(cmds.size() == (visible ? 5 : 3));
    const auto i = visible ? 1 : 0;
    CHECK(cmds[i].kind == Kind::text);
    const auto& paint = cmds[i].text;
    CHECK(paint.content == "A1234Z" && paint.lines.size() == 1 && paint.glyphs.size() == 6);
    const auto& g = paint.glyphs;
    CHECK(close_to(g[5].origin.x, origin.x));
    CHECK(close_to(g[0].origin.x + g[0].advance, origin.x + draft.width()));
    for (std::size_t j = 1; j < g.size(); ++j) {
      CHECK(g[j].key.byte_offset == j && g[j].advance > 0);
      CHECK(close_to(g[j].origin.x + g[j].advance, g[j - 1].origin.x));
    }
    const auto start = draft.start_rect(origin), caret = draft.caret_rect(origin);
    CHECK(close_to(start.origin.x, g[0].origin.x) && close_to(caret.origin.x, g[3].origin.x));
    CHECK(close_to(start.origin.y, origin.y) && close_to(caret.origin.y, origin.y));
    if (visible) {
      CHECK(cmds.front().kind == Kind::text_selection && cmds.back().kind == Kind::text_caret);
      const auto& s = cmds.front().text_selection;
      CHECK(!s.range.collapsed && s.range.start == 2 && s.range.end == 4);
      CHECK(close_to(s.rect.origin.x, caret.origin.x));
      CHECK(close_to(s.rect.origin.x + s.rect.size.width, g[1].origin.x));
      const auto& c = cmds.back().text_caret;
      CHECK(c.byte_offset == 4 && close_to(c.rect.origin.x, caret.origin.x));
      CHECK(close_to(c.rect.origin.y, caret.origin.y) && close_to(c.rect.size.height, caret.size.height));
    }
    CHECK(cmds[i + 1].kind == Kind::solid_rect && cmds[i + 2].kind == Kind::solid_rect);
    const auto thin = cmds[i + 1].solid_rect.rect, thick = cmds[i + 2].solid_rect.rect;
    const float pixel = 1.0F / scale.value;
    CHECK(thin.size.height >= pixel && close_to(thick.size.height, 2 * thin.size.height));
    CHECK(close_to(thin.origin.x, g[2].origin.x) && close_to(thick.origin.x, g[4].origin.x));
    CHECK(close_to(thin.origin.x + thin.size.width + pixel, start.origin.x));
    CHECK(close_to(thick.origin.x + thick.size.width + pixel, thin.origin.x));
  }
  CHECK(cache.lookup_count() == 0);
  return true;
}

bool wrapped() {
  TextModel model("WW");
  model.set_selection(1, 1);
  model.set_composition({.text = "WWWW", .caret_begin = 0, .caret_end = 4, .clauses = {{0, 4}}});
  const auto width = TextCompositionLayout(model, {}, 20, {}).width();
  const TextCompositionLayout layout(model, {}, 20, {}, width * .4F);
  const Point origin{20, 30};
  PaintList list;
  layout.paint(list, {origin, {500, 1}}, {});
  const auto cmds = list.commands();
  CHECK(cmds.size() == 8 && cmds[3].kind == Kind::text && cmds[7].kind == Kind::text_caret);
  const auto& lines = cmds[3].text.lines;
  CHECK(lines.size() == 3 && width > 0 && close_to(layout.width(), width));
  const float unit = width / 6;
  for (std::size_t i = 0; i < 3; ++i) {
    CHECK(lines[i].byte_start == 2 * i && lines[i].byte_end == 2 * i + 2);
    CHECK(cmds[i].kind == Kind::text_selection && cmds[i + 4].kind == Kind::solid_rect);
    const auto selection = cmds[i].text_selection.rect, mark = cmds[i + 4].solid_rect.rect;
    CHECK(close_to(selection.origin.y, origin.y + lines[i].origin.y));
    CHECK(close_to(selection.origin.x, origin.x + (i == 0 ? unit : 0)));
    CHECK(close_to(selection.size.width, i == 1 ? 2 * unit : unit));
    CHECK(close_to(mark.origin.x, selection.origin.x) && close_to(mark.size.width + 1, selection.size.width));
    CHECK(mark.origin.y > selection.origin.y && mark.origin.y < selection.origin.y + selection.size.height);
  }
  const auto start = layout.start_rect(origin), caret = layout.caret_rect(origin);
  CHECK(close_to(start.origin.x, origin.x + unit) && close_to(start.origin.y, origin.y));
  CHECK(close_to(caret.origin.x, start.origin.x) && close_to(caret.origin.y, origin.y + lines[2].origin.y));
  CHECK(cmds[7].text_caret.byte_offset == 5 && close_to(cmds[7].text_caret.rect.origin.y, caret.origin.y));
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  if (!wrapped()) return 1;
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (float scale : {1.0F, 1.5F})
      for (bool visible : {false, true})
        if (!directional({scale}, visible)) return 2;
  }
  return 0;
}
