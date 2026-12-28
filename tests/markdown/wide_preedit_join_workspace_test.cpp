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
#include <utility>

namespace {
using namespace cgpui;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool near_x(float a, float b) { return std::abs(a - b) < .1F; }

struct Case { std::size_t head_bytes, anchor_bytes, retained; bool rtl; };

bool exercise(bool reverse, Case c) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  constexpr std::size_t middle = 4096;
  const auto raw = reverse ? "\u2068" + std::string(c.head_bytes - 3, '!')
                           : std::string(c.head_bytes, 'W');
  // Retain only the prefix before the anchor (RLO), or the suffix
  // after it (Hebrew first strong for FSI). No selected line survives.
  const std::string removed(c.anchor_bytes - c.retained, 'L');
  const auto other = reverse ? removed + "א\u2069" + std::string(c.retained - 5, '!')
                             : "\u202e" + std::string(c.retained - 3, 'X') + removed;
  std::string gap = "\r\n";
  for (int i = 0; i < 24; ++i) gap += "L\u202c\r\n";
  const auto source = reverse ? raw + gap + other : other + gap + raw;
  const auto head = reverse ? middle : other.size() + gap.size() + middle;
  const auto anchor = reverse ? source.size() - c.retained : c.retained;
  CHECK(e.reset(source) && e.select(anchor, head));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  win.draw_frame();
  const auto view = w.source_window();
  CHECK(view && view->line_bytes == raw.size() && view->begin > 3 && view->end < raw.size());
  CHECK(view->begin < middle && middle < view->end && view->end - view->begin <= 3840);
  const auto original = raw.substr(view->begin, view->end - view->begin);
  const auto at = middle - view->begin;
  const auto start = reverse ? at : 0;
  const std::string preedit = reverse ? "??" : "12";
  const auto draft = reverse ? original.substr(0, at) + preedit : preedit + original.substr(at);
  PaintList list;
  std::optional<ImeTextInputPlacement> ime;
  const auto draw = [&] {
    win.draw_frame();
    list.clear();
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
      list.set_scale(cx.scale);
      w.paint(list, workbench_theme(cx.runtime.system_appearance()));
    });
  };
  const auto inspect = [&](bool rich, int cursor) {
    draw();
    CHECK(w.preview_active() == rich && w.composing() == bool(cursor));
    CHECK(e.document().source() == source && !e.can_undo() && e.anchor() == anchor && e.head() == head);
    CHECK(ime && ime->candidate_rect && ime->surrounding_text == original);
    CHECK(ime->byte_offset == at && ime->selection_anchor == (reverse ? original.size() : 0));
    int drafts = 0, originals = 0;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text) continue;
      const auto& p = cmd.text;
      if (p.content != draft && p.content != original) continue;
      CHECK(cmd.clip_rect);
      const bool active = (cmd.clip_rect->origin.x > 640) == rich;
      if (p.content == original) {
        CHECK(!cursor || !active);
        ++originals;
        continue;
      }
      ++drafts;
      CHECK(cursor && active && p.lines.size() == 1 && p.glyphs.size() == draft.size());
      const auto& a = p.glyphs[start];
      const auto& b = p.glyphs[start + 1];
      CHECK(a.key.byte_offset == start && b.key.byte_offset == start + 1);
      CHECK(a.advance > 0 && b.advance > 0 && (a.origin.x > b.origin.x) == c.rtl);
      // The workspace pans the row to the caret. Compare against actual
      // painted glyphs on each redraw, never an assumed scroll offset.
      CHECK(near_x(ime->rect.origin.x, a.origin.x + (c.rtl ? a.advance : 0)));
      const auto& last = cursor == 1 ? a : b;
      CHECK(near_x(ime->candidate_rect->origin.x, last.origin.x + (c.rtl ? 0 : last.advance)));
    }
    CHECK(drafts == (cursor ? 1 : 0) && originals == 2 - drafts);
    return true;
  };
  for (bool rich : {false, true}) {
    if (rich) win.dispatch_keystroke({.key_code = 117}); // F6
    CHECK(inspect(rich, 0));
    for (int cursor : {1, 2}) {
      CHECK(win.dispatch_platform_event(ImeComposition{
          .text = preedit, .preedit_cursor_begin = cursor, .preedit_cursor_end = cursor}));
      CHECK(inspect(rich, cursor));
    }
    CHECK(inspect(rich, 2));
    CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
    CHECK(inspect(rich, 0));
  }
  if (c.anchor_bytes == c.retained) {
    win.dispatch_keystroke({.key_code = 117}); // Commit the same text in source mode.
    CHECK(win.dispatch_platform_event(ImeComposition{.text = preedit}));
    CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = preedit}));
    draw();
    const auto a = reverse ? head : anchor, b = reverse ? anchor : head;
    CHECK(!w.composing() && !w.preview_active() && e.document().line_count() == 1);
    CHECK(e.document().source() == std::string(source).replace(a, b - a, preedit));
    int matches = 0;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text || !cmd.text.content.contains(preedit)) continue;
      const auto& glyphs = cmd.text.glyphs;
      const auto byte = cmd.text.content.find(preedit);
      for (std::size_t i = 1; i < glyphs.size(); ++i)
        if (glyphs[i - 1].key.byte_offset == byte && glyphs[i - 1].origin.x > glyphs[i].origin.x) ++matches;
    }
    CHECK(matches == 2 && e.undo() && e.document().source() == source && e.anchor() == anchor && e.head() == head);
  }
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  for (bool reverse : {false, true}) {
    const std::size_t keep = reverse ? 5 : 4;
    // Each unmodified endpoint line and the joined draft must separately
    // fit. The selected CRLF lines between them are not part of the budget.
    constexpr auto exact = 65536 - 4096 - 2;
    const Case cases[]{
        {reverse ? 8195U : 8192U, keep, keep, true},
        {65536, 65536, keep, true}, {65537, 8, keep, false}, {8192, 65537, keep, false},
        {8192, 65536, exact, true}, {8192, 65536, exact + 1, false},
    };
    for (auto c : cases) if (!exercise(reverse, c)) {
      std::cerr << "reverse=" << reverse << " head=" << c.head_bytes
                << " anchor=" << c.anchor_bytes << " retained=" << c.retained << '\n';
      return 1;
    }
  }
  return 0;
}
