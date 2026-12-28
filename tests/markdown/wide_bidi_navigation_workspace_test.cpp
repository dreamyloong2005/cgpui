#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

bool exercise(bool rich) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  std::string rtl;
  for (int i = 0; i < 2400; ++i) rtl += "\u05d0";
  CHECK(e.reset("A\r\nL" + rtl + "R\r\nZ"));
  constexpr std::size_t base = 3, lo = base + 1;
  const auto hi = lo + rtl.size();
  CHECK(e.select(base, base));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  const auto key = [&](unsigned code, bool shift = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift}});
  };
  const auto at = [&](std::size_t pos) { return e.anchor() == pos && e.head() == pos; };
  const auto draw = [&] {
    win.draw_frame();
    CHECK(w.preview_active() == rich && !e.table_range());
    const auto slice = w.source_window();
    const auto& doc = e.document();
    const auto line = doc.line_at(e.head());
    const auto raw = doc.line(line);
    CHECK(slice && slice->line_bytes == raw.size() && slice->end <= raw.size());
    const auto first = doc.line_start(line) + slice->begin;
    const auto last = doc.line_start(line) + slice->end;
    CHECK(first <= e.head() && e.head() <= last && last - first <= 3840);
    bool placed = false;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      const auto& ime = cx.platform_window.state().ime_text_input_placement;
      placed = ime && ime->candidate_rect && (ime->candidate_rect->origin.x > 640) == rich &&
          ime->surrounding_text == raw.substr(slice->begin, last - first) &&
          ime->byte_offset == e.head() - first &&
          ime->selection_anchor == std::clamp(e.anchor(), first, last) - first;
    });
    CHECK(placed);
    return true;
  };
  win.draw_frame();
  if (rich) key(117);
  CHECK(draw());

  // L and the final Alef share a visual edge but cannot fit in one slice.
  key(39);
  CHECK(at(lo));
  key(39, true);
  CHECK(e.anchor() == lo && e.head() == hi && draw());
  key(37, true);
  CHECK(at(lo) && draw());
  // Repeat without drawing: the next key must not use the previous slice.
  key(39);
  CHECK(at(hi));
  key(39);
  CHECK(at(hi - 2) && draw());
  key(37);
  key(37);
  key(37);
  CHECK(at(base) && draw());

  // The very same two bytes have the opposite affinity next to R.
  CHECK(e.select(hi + 1, hi + 1) && draw());
  key(37);
  CHECK(at(hi));
  key(37);
  CHECK(at(lo) && draw());
  key(37);
  CHECK(at(lo + 2));

  // Collapse to the outside of the selected ink, not a logical min/max.
  CHECK(e.select(lo, hi) && draw());
  key(37);
  CHECK(at(hi));
  key(39);
  CHECK(at(hi - 2));
  CHECK(e.select(hi, lo) && draw());
  key(39);
  CHECK(at(lo));
  key(37);
  CHECK(at(lo + 2) && !e.can_undo());

  // Cross real CRLF breaks in both directions, including wide to wide.
  CHECK(e.reset("A\r\n" + rtl + "\r\n" + rtl + "\r\nZ") && e.select(1, 1));
  const auto second = base + rtl.size() + 2;
  win.draw_frame();
  key(39);
  CHECK(at(base + rtl.size()) && draw());
  key(37);
  CHECK(at(1));
  CHECK(e.select(base, base));
  key(39);
  CHECK(at(second + rtl.size()) && draw());
  key(37);
  CHECK(at(base));
  CHECK(e.select(second, second));
  key(39);
  CHECK(at(second + rtl.size() + 2));
  key(37);
  CHECK(at(second) && draw());

  // Same revision and length, but opposite directions at the hard break.
  CHECK(e.reset(rtl + "\r\n" + std::string(rtl.size(), 'x')));
  key(39);
  CHECK(at(rtl.size() + 2));
  key(37);
  CHECK(at(0));
  CHECK(e.reset(rtl));
  key(39);
  CHECK(at(0) && e.select(rtl.size(), rtl.size()));
  key(37);
  CHECK(at(rtl.size()));
  CHECK(e.reset("x👋🏻x" + rtl) && e.select(1, 1));
  key(39);
  CHECK(at(9));
  CHECK(e.reset("\u202e" + std::string(65534, 'a')) && e.select(100, 100));
  key(39);
  CHECK(at(101)); // Over budget: keep logical grapheme movement.

  // Only the offscreen override changes. Press the key before re-layout.
  CHECK(e.reset("A\r\n\u202e" + std::string(8192, 'W') + "\u202c"));
  const auto middle = base + 4096;
  CHECK(e.select(middle, middle) && draw() && w.source_window()->begin > 3);
  key(39);
  CHECK(at(middle - 1) && draw());
  CHECK(e.select(base, base + 3) && e.replace("\u202d") && e.select(middle, middle));
  key(39);
  CHECK(at(middle + 1) && draw());
  CHECK(e.undo() && e.select(middle, middle));
  key(39);
  CHECK(at(middle - 1) && draw());
  return true;
}
} // namespace

int main() {
  const auto saved = default_text_shaping_backend();
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (bool rich : {false, true}) {
      if (!exercise(rich)) {
        std::cerr << "backend=" << int(backend) << " rich=" << rich << '\n';
        return 1;
      }
    }
  }
  set_default_text_shaping_backend(saved);
  return 0;
}
