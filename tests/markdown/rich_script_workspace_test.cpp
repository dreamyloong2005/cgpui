#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <cmath>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;
struct Script { Text name, letter, marks; };
constexpr Script scripts[]{
    {"Syriac", "\u0712", "\u0730\u0741"},
    {"SyriacSupplement", "\u0860", "\u0732\u0741"},
    {"NKo", "\u07d3", "\u07eb\u07f2"},
    {"Mandaic", "\u0841", "\u085a\u085b"},
    {"Adlam", "\U0001e92a", "\U0001e946\U0001e94a"},
};
bool close_x(float a, float b) { return std::abs(a - b) < .05F; }

// Shape the entire word in each face, not three isolated letters. A font
// may lack the script or share its regular and bold glyphs. Compare against
// the host's own whole-word result, not a specific medial glyph ID.
bool glyphs(const TextPaint& p, bool bold, std::size_t left, std::size_t right, float& selected) {
  CHECK(p.lines.size() == 1 && !p.glyphs.empty() && p.rich_text_runs.size() == 3);
  const auto& middle = p.rich_text_runs[1];
  CHECK(middle.byte_start == left && middle.byte_end == right);
  CHECK(bold ? middle.attributes.font_weight == font_weight_bold : middle.attributes.font_style == FontStyle::italic);
  const auto regular = shape_text(p.content, p.font, p.font_size, p.scale);
  auto face = p.font;
  if (regular.used_backend != TextShapingBackend::deterministic_fallback) {
    if (bold) face.weight = font_weight_bold;
    else face.style = FontStyle::italic;
  }
  const auto styled = shape_text(p.content, face, p.font_size, p.scale);
  CHECK(regular.used_backend == styled.used_backend);
  std::size_t i = 0;
  float width = 0;
  for (const auto& run : p.rich_text_runs) {
    const bool active = run.byte_start == left;
    for (auto ref : text_glyph_paint_metadata(active ? styled : regular)) {
      if (ref.key.byte_offset < run.byte_start || ref.key.byte_offset >= run.byte_end) continue;
      ref.key.glyph_index = i;
      CHECK(i < p.glyphs.size() && p.glyphs[i].key == ref.key && close_x(p.glyphs[i].advance, ref.advance));
      if (active) selected += ref.advance;
      width += ref.advance;
      ++i;
    }
  }
  CHECK(i == p.glyphs.size() && close_x(p.lines.front().size.width, width));
  return true;
}

bool exercise(Script script, bool reverse, bool bold) {
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  const std::string letter(script.letter), marker = bold ? "**" : "*";
  const auto unit = std::string(letter).append(script.marks);
  const auto word = letter + unit + letter, source = letter + marker + unit + marker + letter;
  const auto left = letter.size(), right = left + unit.size();
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  CHECK(e.reset(word));
  // Reject every byte inside the cluster, including the start of each
  // mark. The marks need not have the same UTF-8 width as the base.
  for (auto end = left + 1; end < right; ++end) CHECK(!e.select(left, end));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto chosen = [&](std::size_t offset) {
    return e.anchor() == offset + (reverse ? right : left) && e.head() == offset + (reverse ? left : right);
  };
  win.draw_frame();
  key(117); // In these RTL words the logical start is at the right edge.
  key(37);
  if (reverse) key(37);
  key(reverse ? 39 : 37, shift);
  CHECK(w.preview_active() && chosen(0) && !e.can_undo());
  key(bold ? 'B' : 'I', ctrl);
  for (bool restored : {false, true}) {
    CHECK(e.document().source() == source && chosen(marker.size()) && e.can_undo() && e.can_redo() == restored);
    PaintList list;
    std::optional<ImeTextInputPlacement> ime;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
      list.set_scale(cx.scale);
      w.paint(list, workbench_theme(cx.runtime.system_appearance()));
    });
    CHECK(ime && ime->candidate_rect && ime->surrounding_text == source);
    CHECK(ime->byte_offset == e.head() && ime->selection_anchor == e.anchor());
    bool preview = false, caret = false, original = false;
    float width = 0, painted = 0;
    for (const auto& c : list.commands()) {
      if (c.kind == PaintCommandKind::text && c.text.content == source) original = c.text.rich_text_runs.empty();
      if (c.kind == PaintCommandKind::text && c.text.content == word)
        preview = glyphs(c.text, bold, left, right, width);
      if (c.kind == PaintCommandKind::text_selection && c.text_selection.rect.origin.x > 640) {
        const auto& s = c.text_selection;
        CHECK(!s.range.collapsed && s.range.start == left && s.range.end == right);
        painted = s.rect.size.width;
      }
      if (c.kind == PaintCommandKind::text_caret) {
        const auto x = c.text_caret.rect.origin.x;
        caret = c.text_caret.byte_offset == (reverse ? left : right) &&
                close_x(x, ime->rect.origin.x) && close_x(x, ime->candidate_rect->origin.x);
      }
    }
    CHECK(original && preview && caret && width > 0 && close_x(painted, width));
    if (restored) break;
    key('X', ctrl);
    CHECK(app.read_from_clipboard() == unit && e.document().source() == letter + letter);
    CHECK(e.head() == left && e.anchor() == left && !e.can_redo());
    key('Z', ctrl);
  }
  key('Z', ctrl);
  CHECK(e.document().source() == word && chosen(0) && !e.can_undo());
  key('Y', ctrl);
  CHECK(e.document().source() == source && chosen(marker.size()));
  key('Y', ctrl);
  CHECK(e.document().source() == letter + letter && !e.can_redo());
  return true;
}
} // namespace

int main() {
  const auto saved = default_text_shaping_backend();
  std::size_t rounds = 0;
  for (const auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (const auto& script : scripts) {
      for (bool reverse : {false, true})
        for (bool bold : {false, true}) {
          if (!exercise(script, reverse, bold)) {
            std::cerr << script.name << " reverse=" << reverse << " bold=" << bold << '\n';
            return 1;
          }
          ++rounds;
        }
    }
  }
  set_default_text_shaping_backend(saved);
  std::cout << "markdown scripts: " << rounds << " format/cut round trips, "
            << 2 * rounds << " directed preview selections\n";
  return 0;
}
