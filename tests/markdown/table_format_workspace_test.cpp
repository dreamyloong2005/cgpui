#include "../../examples/markdown/scene.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using ViewText = std::string_view;

// Compare every populated field, not just the active corner. Changing only
// font attributes without changing the painted face must not pass.
bool face(const TextPaint& text, bool bold, bool italic, bool strike) {
  if (text.rich_text_runs.size() != 1 || text.glyphs.empty()) return false;
  const auto& run = text.rich_text_runs.front();
  const auto& a = run.attributes;
  if (run.byte_start || run.byte_end != text.content.size() ||
      (a.font_weight == font_weight_bold) != bold || (a.font_style == FontStyle::italic) != italic ||
      a.decorations != (strike ? RichTextDecoration::strikethrough : RichTextDecoration::none)) return false;
  auto font = text.font;
  if (bold) font.weight = font_weight_bold;
  if (italic) font.style = FontStyle::italic;
  auto run_shape = shape_text(text.content, font, text.font_size, text.scale);
  if (run_shape.used_backend == TextShapingBackend::deterministic_fallback)
    run_shape = shape_text(text.content, text.font, text.font_size, text.scale);
  const auto expected = text_glyph_paint_metadata(run_shape);
  return std::ranges::equal(text.glyphs, expected, [](const auto& g, const auto& ref) {
    return g.key == ref.key && std::abs(g.advance - ref.advance) < .01F;
  });
}
} // namespace

int main() {
  constexpr KeyboardModifiers ctrl{.control = true}, both{.shift = true, .control = true};
  constexpr KeyboardModifiers cmd{.super = true}, cmd_shift{.shift = true, .super = true};
  constexpr ViewText initial = "| Bank | Tide | **Depth** | Flag |\r\n| --- | :--- | ---: | --- |\n"
                               "| East |  South  |   | Red |\r| West | North | High | Blue |";
  constexpr markdown::TableRange reverse{0, 2, 2, 0, 1};
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& doc = e.document();
  CHECK(e.reset(initial) && e.find("High") && app.write_to_clipboard("untouched"));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}, bool repeat = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods, .repeated = repeat});
    win.draw_frame();
  };
  const auto check = [&](const std::string& mark) {
    const auto field = [&](const char* word) { return mark + word + mark; };
    const auto header = "| Bank | " + field("Tide") + " | " + field("Depth") + " | Flag |";
    const auto expected = header + "\r\n| --- | :--- | ---: | --- |\n| East |  " + field("South") +
                          "  |   | Red |\r| West | " + field("North") + " | " + field("High") + " | Blue |";
    if (doc.source() != expected || !w.preview_active() || e.table_range() != reverse ||
        e.table_cell() != markdown::TableCell{0, 1, e.anchor(), e.head()} ||
        doc.source().substr(e.anchor(), e.head() - e.anchor()) != field("Tide")) return false;
    auto frame = observer.latest(win);
    if (!frame) return false;
    const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto preview = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (source == frame->nodes.end() || preview == frame->nodes.end() || !preview->element_id ||
        preview->element_id != frame->input.keyboard_focus_element_owner ||
        source->value != "Line 1 of 4: " + header + "  [Cells 3:3 to 1:2]" ||
        preview->value != "Line 1 of 4: Bank │ Tide │ Depth │ Flag  [Cells 3:3 to 1:2]") return false;
    PaintList list;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      list.set_scale(cx.scale);
      w.paint(list, workbench_theme(cx.runtime.system_appearance()));
    });
    unsigned rows = 0, cells = 0, styled = 0, plain = 0;
    for (const auto& c : list.commands()) {
      if (c.kind == PaintCommandKind::text_selection) {
        if (c.text_selection.rect.size.width <= 0) return false;
        if (c.text_selection.rect.origin.x < 560) ++rows;
        else ++cells;
      }
      if (c.kind != PaintCommandKind::text || c.text.bounds.origin.x < 560) continue;
      const auto& word = c.text.content;
      const bool target = word == "Tide" || word == "Depth" || word == "South" || word == "North" || word == "High";
      if (!face(c.text, target && mark.contains("**"), target && mark == "***", target && mark == "~~")) return false;
      if (target) ++styled;
      else ++plain;
    }
    return rows == 3 && cells == 6 && styled == 5 && plain == 6;
  };
  win.draw_frame();
  key(117);
  key(37, both);
  key(38, both);
  key(38, both);
  const auto revision = e.revision();
  CHECK(e.table_range() == reverse && e.copy_table_range() == "Tide\t**Depth**\nSouth\t\nNorth\tHigh");
  key('B', ctrl);
  CHECK(check("**") && e.revision() == revision + 1);
  key('B', ctrl, true);
  key('I', cmd, true);
  key('X', both, true);
  CHECK(check("**") && e.revision() == revision + 1);
  key('I', cmd);
  CHECK(check("***") && e.revision() == revision + 2);
  key('I', ctrl);
  CHECK(check("**"));
  key('B', cmd);
  CHECK(check(""));
  key('X', both);
  CHECK(check("~~") && app.read_from_clipboard() == "untouched");
  key('X', cmd_shift);
  CHECK(check("") && e.revision() == revision + 6 && app.read_from_clipboard() == "untouched");
  for (auto mark : {"~~", "", "**", "***", "**"}) {
    key('Z', ctrl);
    CHECK(check(mark));
  }
  key('Z', ctrl);
  CHECK(!e.can_undo() && doc.source() == initial && e.table_range() == reverse);
  key('Y', ctrl);
  CHECK(check("**"));
  key('C', ctrl);
  CHECK(app.read_from_clipboard() == "**Tide**\t**Depth**\n**South**\t\n**North**\t**High**");

  // Replaying the transaction in source mode restores only the active
  // field, not an invisible rectangle with six clipboard targets.
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && !e.table_range() && doc.source() == initial);
  key('Y', ctrl);
  key('C', ctrl);
  CHECK(!e.table_range() && app.read_from_clipboard() == "**Tide**");

  // Only the combined removal exposes a rule and promotes the previous
  // paragraph. No partial edit, clipboard cut, or destruction of redo.
  constexpr ViewText unsafe = "a|b\n~~---~~|~~---~~\n---|---\nx|y";
  CHECK(e.reset(unsafe) && e.find("~~---~~"));
  key(117);
  key(39, both);
  const auto area = e.table_range();
  CHECK(area && area->first_line == 1 && area->head_column == 1);
  key('B', ctrl);
  CHECK(e.can_undo());
  key('Z', ctrl);
  const auto before = e.revision();
  const auto bytes = e.history_bytes();
  key('X', both);
  CHECK(e.revision() == before && e.history_bytes() == bytes && !e.can_undo() && e.can_redo());
  CHECK(doc.source() == unsafe && e.table_range() == area && app.read_from_clipboard() == "**Tide**");
  return 0;
}
