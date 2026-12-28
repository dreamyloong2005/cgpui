#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/renderer/text/text_shaping_backend.hpp"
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

// Replacing only the hard break can join an override to the draft or
// change the first strong letter in an isolate. Neither line is sliced.
bool exercise(bool rich, bool reverse, std::string tail) {
  const std::string before = reverse ? "\u2068" : "\u202eX";
  const auto after = reverse ? "א\u2069" + tail : tail;
  const std::string insert = reverse ? "??" : "12";
  const auto source = before + "\r\n" + after;
  const auto head = before.size() + (reverse ? 0 : 2);
  const auto anchor = before.size() + (reverse ? 2 : 0);
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& work = scene->workspace;
  auto& editor = work.editor();
  CHECK(editor.reset(source) && editor.select(anchor, head));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  win.draw_frame();
  if (rich) win.dispatch_keystroke({.key_code = 117});
  win.draw_frame();
  CHECK(!work.source_window() && work.preview_active() == rich);
  CHECK(win.dispatch_platform_event(ImeComposition{
      .text = insert, .preedit_cursor_begin = 1, .preedit_cursor_end = 1}));
  for (bool commit : {false, true}) {
    if (commit) CHECK(win.dispatch_platform_event(ImeComposition{
        .phase = ImeCompositionPhase::commit, .text = insert}));
    win.draw_frame();
    PaintList list;
    std::optional<ImeTextInputPlacement> ime;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
      list.set_scale(cx.scale);
      work.paint(list, workbench_theme(cx.runtime.system_appearance()));
    });
    CHECK(work.composing() != commit && ime && ime->candidate_rect);
    const auto joined = before + insert + after;
    CHECK(editor.document().source() == (commit ? joined : source));
    if (!commit) {
      CHECK(!editor.can_undo() && editor.head() == head && editor.anchor() == anchor);
      CHECK(ime->surrounding_text == (reverse ? before : after));
      CHECK(ime->selection_anchor == ime->byte_offset && ime->byte_offset == (reverse ? before.size() : 0));
    }
    const auto expected = commit ? joined : reverse ? before + insert : insert + after;
    int hits = 0;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text || cmd.text.content != expected) continue;
      const auto& glyphs = cmd.text.glyphs;
      for (std::size_t i = 1; i < glyphs.size(); ++i) {
        const auto& a = glyphs[i - 1];
        const auto& b = glyphs[i];
        if (a.key.byte_offset != expected.find(insert)) continue;
        CHECK(a.origin.x > b.origin.x && b.key.byte_offset == a.key.byte_offset + 1);
        if (!commit) CHECK(std::abs(ime->candidate_rect->origin.x - a.origin.x) < .1F);
        ++hits;
      }
    }
    CHECK(hits == (commit ? 2 : 1));
  }
  CHECK(editor.undo() && editor.document().source() == source && editor.head() == head && editor.anchor() == anchor);
  return true;
}

bool projected_field(bool table) {
  const std::string prefix = "\u202eX\r\n";
  const auto source = prefix + (table ? "Y|Z\n---|---\nA|B" : "**Y**");
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& work = scene->workspace;
  auto& editor = work.editor();
  CHECK(editor.reset(source) && editor.select(prefix.size() - 2, source.find('Y')));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  win.draw_frame();
  win.dispatch_keystroke({.key_code = 117});
  win.draw_frame();
  CHECK(work.preview_active() && !work.source_window());
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "12"}));
  win.draw_frame();
  PaintList list;
  work.paint(list, workbench_theme({}));
  int hits = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text || cmd.text.content != "12Y") continue;
    const auto& glyphs = cmd.text.glyphs;
    CHECK(glyphs.size() == 3 && glyphs[0].origin.x < glyphs[1].origin.x);
    ++hits;
  }
  CHECK(hits == 1 && win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  CHECK(!work.composing() && editor.document().source() == source && !editor.can_undo());
  return true;
}
} // namespace

int main() {
  cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::deterministic_fallback);
  bool ok = true;
  for (bool rich : {false, true}) for (bool reverse : {false, true}) for (auto tail : {"", "W"})
    if (!exercise(rich, reverse, tail)) {
      std::cerr << "rich=" << rich << " reverse=" << reverse << " tail=" << tail << '\n';
      ok = false;
    }
  return ok && projected_field(false) && projected_field(true) ? 0 : 1;
}
