#include "selection_fixture.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace selection_fixture;
  using enum SelectionPhase;
  Rig t;
  t.win.dispatch_window_focus(true);
  auto& r = t.reader;
  auto& log = *t.log;
  auto& win = t.win;
  const auto selection = [&] { return r.status().selection; };
  const auto empty = [&] {
    const auto s = selection();
    return !s.bytes && !s.rectangles && r.selected_text().empty() && t.view.marks.empty();
  };
  const auto cleared = [&] {
    return selection().phase == idle && empty() && !win.input_state().pointer_captured;
  };
  // Stop the first extraction, not an assumed number of calls per drag.
  // The mock returns a real text layer even after the stop request.
  const auto hold = [&](unsigned glyph) {
    log.arm(1);
    t.button(true, t.at(glyph));
    return win.input_state().pointer_captured && t.until([&] { return log.blocked.load(); }) &&
           selection().phase == loading && !log.stopped && empty();
  };
  const auto open = [&](const char* file) {
    r.open(file);
    if (!t.update() || !cleared() || selection().enabled) return false;
    r.set_text_selection(true);
    return t.update() && selection().enabled;
  };

  CHECK(t.app.write_to_clipboard("safe") && open("three"));
  // No character intersects the visible centre at 400%. A click on
  // blank paper must not copy a glyph hidden outside the viewport.
  CHECK(r.zoom_by(12) && t.update());
  for (int turn = 0; turn < 4; ++turn) {
    CHECK(t.drag({170, 175}, {170, 175}) && selection().phase == no_text && empty());
    r.rotate();
    CHECK(t.update());
  }
  t.key('C', {.control = true});
  CHECK(t.app.read_from_clipboard() == "safe");
  r.reset_view();
  CHECK(t.update());
  CHECK(t.drag(t.at(2), t.at(2)) && r.selected_text() == "🌊");
  CHECK(hold(0));
  t.button(false, t.at(0));
  CHECK(!win.input_state().pointer_captured);
  t.key('C', {.control = true});
  CHECK(t.app.read_from_clipboard() == "safe");
  t.button(true, t.at(1));
  CHECK(log.stopped && selection().phase == loading);
  win.dispatch_pointer_move(t.at(3));
  t.button(false, t.at(3));
  log.resume.release();
  CHECK(t.settle() && selection().phase == ready && r.selected_text() == "海🌊Z");
  CHECK(t.view.marked(t.at(1)) && !t.view.marked(t.at(0)));
  r.clear_selection();
  CHECK(t.update() && cleared() && selection().enabled);

  CHECK(hold(2));
  (void)win.dispatch_platform_event(PointerCaptureChanged{.captured = false});
  CHECK(log.stopped);
  log.resume.release();
  t.button(false, t.at(3));
  CHECK(t.settle() && cleared());
  CHECK(hold(1));
  win.dispatch_window_focus(false);
  CHECK(log.stopped);
  log.resume.release();
  win.dispatch_window_focus(true);
  t.button(false, t.at(1));
  CHECK(t.settle() && cleared());

  CHECK(hold(1));
  t.view.hidden = true;
  win.draw_frame();
  CHECK(log.stopped && !r.status().ready && selection().enabled && cleared());
  log.resume.release();
  CHECK(t.until([&] { return t.drained(); }) && cleared());
  t.view.hidden = false;
  CHECK(t.update() && selection().enabled && cleared());

  // A page change needs new raster work. The provider guard checks that it
  // never runs concurrently with the cancelled extraction on the same lane.
  CHECK(hold(2));
  t.button(false, t.at(2));
  CHECK(r.go_to(2) && log.stopped);
  win.draw_frame();
  log.resume.release();
  CHECK(t.settle() && r.status().page == 2 && cleared());
  CHECK(t.drag(t.at(3), t.at(3)) && r.selected_text() == "X");
  CHECK(hold(0));
  r.open("locked");
  CHECK(log.stopped && !selection().enabled && r.selected_text().empty());
  win.draw_frame();
  log.resume.release();
  CHECK(t.settle() && !r.status().page && cleared());

  // Denied access is not a blank scan, nor is either a page-render failure.
  t.key('T');
  CHECK(t.drag(t.at(0), t.at(1)) && selection().phase == error && !selection().error.empty());
  CHECK(empty() && r.status().ready && r.status().error.empty());
  t.key('C', {.super = true});
  CHECK(t.app.read_from_clipboard() == "safe");
  CHECK(open("blank") && t.drag(t.at(0), t.at(2)));
  CHECK(selection().phase == no_text && empty() && r.status().ready && r.status().error.empty());

  CHECK(open("three") && hold(3));
  r.close();
  CHECK(log.stopped && !selection().enabled && r.selected_text().empty());
  win.draw_frame();
  log.resume.release();
  CHECK(t.until([&] { return t.drained(); }) && cleared() && !r.status().pages);
  CHECK(t.view.valid && !log.violated);
  return 0;
}
