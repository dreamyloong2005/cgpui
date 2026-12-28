#include "../../examples/markdown/scene.hpp"
#include "cgpui/renderer/text/text_shaping_backend.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <string>
#include <utility>

namespace {
using namespace cgpui;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool exercise(bool rich, bool bullet, bool wide) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  std::string text;
  if (bullet) {
    // The source fits exactly; substituting "• " for "- " overflows.
    text = "- " + std::string(3838, 'a') + "\r\n";
    for (int i = 0; i < 2400; ++i) text += "א";
  } else {
    text = "A\r\nאב🏻" + std::string(wide ? 4000 : 1, 'x');
  }
  const std::size_t end = bullet ? 3840 : 1;
  CHECK(e.reset(text) && e.select(end, end));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  win.draw_frame();
  if (rich) {
    win.dispatch_keystroke({.key_code = 117}); // F6
    win.draw_frame();
  }
  CHECK(w.preview_active() == rich && !e.table_range());
  constexpr unsigned left = 37, right = 39;
  const auto step = [&](unsigned key, bool shift, std::size_t head) {
    const auto anchor = shift ? e.anchor() : head;
    win.dispatch_keystroke({.key_code = key, .modifiers = {.shift = shift}});
    win.draw_frame();
    if (e.head() == head && e.anchor() == anchor) return true;
    std::cerr << "key=" << key << " shift=" << shift << " expected " << anchor << ':' << head
              << " got " << e.anchor() << ':' << e.head() << '\n';
    return false;
  };
  if (bullet) {
    const auto first = w.source_window();
    CHECK(first && !first->begin && first->end == end && first->line_bytes == end);
    // The facing edge of the next RTL row is its logical end, not
    // the byte after CRLF. Both directions must restore the Shift anchor.
    const auto far = text.size();
    CHECK(step(right, true, far));
    const auto second = w.source_window();
    CHECK(second && second->begin > 0 && second->end == 4800);
    CHECK(step(left, true, end));
    CHECK(step(right, false, far));
    CHECK(step(left, true, end) && step(right, true, far));
    CHECK(step(right, false, far - 2) && step(left, false, far));
    CHECK(step(left, false, end));
  } else {
    // Bet and the modifier have distinct renderer columns. Markdown
    // forbids byte 7 at *both* visual edges where that byte occurs.
    CHECK(!e.select(7, 7));
    CHECK(step(right, false, 5));
    CHECK(w.source_window().has_value() == wide);
    CHECK(step(left, false, end));
    for (bool shift : {false, true}) {
      for (auto pos : {5, 3, 11, 12}) CHECK(step(right, shift, pos));
      for (auto pos : {11, 3, 5, 1}) CHECK(step(left, shift, pos));
    }
    // A logical min/max fallback would collapse [3,11] to 3 on Left.
    // The first editable stop from the left of the highlighted ink is 5.
    for (bool reverse : {false, true}) {
      for (auto key : {left, right}) {
        CHECK(e.select(reverse ? 11 : 3, reverse ? 3 : 11));
        win.draw_frame();
        CHECK(step(key, false, key == left ? 5 : 11));
      }
    }
    CHECK(step(left, true, 3) && step(left, true, 5));
    CHECK(step(right, true, 3) && step(right, true, 11));
  }
  CHECK(!e.can_undo() && e.document().source() == text && w.preview_active() == rich);
  return true;
}
} // namespace

int main() {
  cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::deterministic_fallback);
  bool ok = true;
  for (bool rich : {false, true}) {
    for (auto [bullet, wide] : {std::pair{true, true}, std::pair{false, true}, std::pair{false, false}}) {
      if (!exercise(rich, bullet, wide)) {
        std::cerr << "rich=" << rich << " bullet=" << bullet << " wide=" << wide << '\n';
        ok = false;
      }
    }
  }
  return ok ? 0 : 1;
}
