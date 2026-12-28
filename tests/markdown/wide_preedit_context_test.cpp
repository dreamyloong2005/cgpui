#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <cmath>
#include <iostream>
#include <optional>
#include <string>

namespace {
using namespace cgpui;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool close_x(float a, float b) { return std::abs(a - b) < .1F; }

// Keep the same visible bytes and selection throughout each pair. Only
// the hidden part of the source selection changes between updates.
bool exercise(bool suffix, std::size_t bytes) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto line = suffix ? "\u2068" + std::string(bytes - 8, '!') + "א\u2069"
                           : "\u202e" + std::string(bytes - 6, '!') + "\u202c";
  const auto head = bytes / 2;
  CHECK(line.size() == bytes && e.reset(line) && e.select(head, head));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  win.draw_frame();
  const auto slice = w.source_window();
  CHECK(slice && slice->begin > 3 && slice->end < bytes - 5);
  const auto original = line.substr(slice->begin, slice->end - slice->begin);
  const auto at = head - slice->begin;
  const auto draft = suffix ? original.substr(0, at) + "??" : "??" + original.substr(at);
  for (const bool remove : {false, true, false}) {
    // When the right edge is selected, retaining the hidden Hebrew
    // letter makes FSI resolve to RLI. Removing it leaves an LRI.
    const auto anchor = suffix ? bytes - (remove ? 3 : 5) : (remove ? 0 : 3);
    CHECK(e.select(anchor, head));
    win.draw_frame();
    CHECK(win.dispatch_platform_event(ImeComposition{
        .text = "??", .preedit_cursor_begin = 2, .preedit_cursor_end = 2}));
    win.draw_frame();
    PaintList list;
    std::optional<ImeTextInputPlacement> ime;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
      list.set_scale(cx.scale);
      w.paint(list, workbench_theme(cx.runtime.system_appearance()));
    });
    CHECK(w.composing() && !e.can_undo() && e.document().source() == line);
    CHECK(ime && ime->candidate_rect && ime->surrounding_text == original && ime->byte_offset == at);
    CHECK(ime->selection_anchor == (suffix ? original.size() : 0));
    const auto first = suffix ? at : 0;
    const bool rtl = bytes <= 65536 && !remove;
    bool found = false;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text || cmd.text.content != draft) continue;
      CHECK(!found && cmd.text.glyphs.size() == draft.size());
      found = true;
      const auto& a = cmd.text.glyphs[first];
      const auto& b = cmd.text.glyphs[first + 1];
      CHECK(a.advance > 0 && b.advance > 0 && (a.origin.x > b.origin.x) == rtl);
      CHECK(close_x(ime->rect.origin.x, a.origin.x + (rtl ? a.advance : 0)));
      CHECK(close_x(ime->candidate_rect->origin.x, b.origin.x + (rtl ? 0 : b.advance)));
    }
    CHECK(found && win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
    win.draw_frame();
    CHECK(!w.composing() && e.anchor() == anchor && e.head() == head);
  }
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  // Even when replacing half the line would fit, never scan a source
  // paragraph beyond the original limit to determine its draft order.
  for (bool suffix : {false, true})
    if (!exercise(suffix, 65536) || !exercise(suffix, 65537)) return 1;
  return 0;
}
