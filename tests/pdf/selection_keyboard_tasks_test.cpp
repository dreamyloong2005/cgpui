#include "selection_fixture.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace selection_fixture;
  using enum SelectionPhase;
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  Rig t;
  auto& r = t.reader;
  auto& w = t.win;
  auto& log = *t.log;
  const auto phase = [&] { return r.status().selection.phase; };
  const auto empty = [&] {
    const auto s = r.status().selection;
    return r.selected_text().empty() && !s.bytes && !s.rectangles && t.view.marks.empty();
  };
  const auto hold = [&] {
    r.clear_selection();
    log.arm(1);
    t.key(39);
    return t.until([&] { return log.blocked.load(); }) && phase() == loading && empty();
  };
  const auto declined = [&](unsigned code, KeyboardModifiers mods) {
    bool consumed = false;
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      consumed = r.handle_event(KeyboardKey{.key_code = code, .modifiers = mods}, cx).consumed;
    });
    return !consumed;
  };
  w.dispatch_window_focus(true);
  r.open("three");
  CHECK(t.update() && t.app.write_to_clipboard("safe"));
  t.key('T');
  const auto owner = *w.input_state().keyboard_focus_element_owner;
  w.release_focus(owner);
  CHECK(declined('A', ctrl) && declined(34, shift));
  w.focus(owner);
  w.dispatch_window_focus(false);
  CHECK(declined(39, {}) && declined(34, shift) && declined('A', ctrl));
  w.dispatch_window_focus(true);
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "ni"}));
  w.draw_frame();
  CHECK(declined(39, shift) && declined('A', ctrl) && declined('C', ctrl));
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.capture_pointer(owner); });
  CHECK(w.input_state().pointer_captured && declined(34, shift) && declined('A', ctrl));
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.release_pointer(owner); });
  CHECK(declined(39, ctrl) && declined('A', {.shift = true, .control = true}));
  CHECK(w.dispatch_platform_event(KeyboardKey{.key_code = 34, .modifiers = shift, .repeated = true}));
  CHECK(t.update() && !r.status().page && !log.reads && phase() == idle);

  // Discrete commands keep their order while one worker is stalled.
  // Key repeat must not accumulate an unbounded tail of extra moves.
  CHECK(hold());
  for (int i = 0; i < 64; ++i)
    CHECK(w.dispatch_platform_event(KeyboardKey{.key_code = 39, .modifiers = shift, .repeated = true}));
  t.key(39, shift);
  t.key('C', ctrl);
  CHECK(empty() && !log.stopped && t.app.read_from_clipboard() == "safe");
  log.resume.release();
  CHECK(t.settle() && r.selected_text() == "A海🌊" && log.reads == 1);
  t.key(34, shift);
  CHECK(t.settle() && r.selected_text() == "A海🌊Z\nB湾帆Y" && log.reads == 2);
  t.key(33, shift);
  CHECK(t.settle() && r.selected_text() == "A海🌊Z" && log.reads == 2);

  CHECK(hold());
  t.key(34, shift);
  t.key(27);
  CHECK(log.stopped && phase() == idle && empty());
  log.resume.release();
  CHECK(t.settle() && phase() == idle && !r.status().page && empty());
  CHECK(hold());
  t.key(34, shift);
  t.key('A', ctrl); // Replace both the running command and its queued extension.
  CHECK(log.stopped && empty());
  log.resume.release();
  CHECK(t.settle() && !r.status().page && r.selected_text() == "A海🌊Z");

  CHECK(hold());
  t.button(true, t.at(2));
  CHECK(log.stopped && w.input_state().pointer_captured);
  t.key(34, shift);
  t.button(false, t.at(2));
  log.resume.release();
  CHECK(t.settle() && r.selected_text() == "🌊" && !r.status().page);

  // A just-released reverse drag is still resolving on the worker.
  // Shift+Right must extend from the actual mouse head, not page start.
  log.arm(1);
  t.button(true, t.at(3));
  w.dispatch_pointer_move(t.at(1));
  t.button(false, t.at(1));
  CHECK(t.until([&] { return log.blocked.load(); }) && phase() == loading);
  t.key(39, shift);
  const bool waited = !log.stopped && empty();
  log.resume.release();
  CHECK(waited && t.settle() && r.selected_text() == "🌊Z");

  // This click sees only blank paper at 400%. Starting the first queued
  // keyboard range must not discard the second queued command.
  r.clear_selection(); // Zoom would otherwise center the previous head.
  CHECK(r.zoom_by(12) && t.update());
  CHECK(t.drag({170, 175}, {170, 175}) && phase() == no_text && empty());
  log.arm(1);
  t.button(true, {170, 175});
  t.button(false, {170, 175});
  CHECK(t.until([&] { return log.blocked.load(); }) && phase() == loading);
  t.key(39);
  t.key(39, shift);
  log.resume.release();
  CHECK(t.settle());
  CHECK(r.selected_text() == "A海");
  CHECK(t.view.marked(t.at(1)));
  r.reset_view();
  CHECK(t.update());

  CHECK(hold());
  w.dispatch_window_focus(false);
  CHECK(log.stopped);
  log.resume.release();
  w.dispatch_window_focus(true);
  CHECK(t.settle() && phase() == idle && empty());
  CHECK(hold());
  t.view.hidden = true;
  w.draw_frame();
  CHECK(log.stopped && r.selected_text().empty());
  log.resume.release();
  CHECK(t.until([&] { return t.drained(); }));
  t.view.hidden = false;
  CHECK(t.update() && hold());
  r.open("locked");
  CHECK(log.stopped && !r.status().selection.enabled);
  log.resume.release();
  CHECK(t.update() && phase() == idle);
  t.key('T');
  t.key('A', ctrl);
  CHECK(t.settle() && phase() == error && !r.status().selection.error.empty() && empty());
  t.key('C', ctrl);
  r.open("blank");
  CHECK(t.update());
  t.key('T');
  t.key(39);
  CHECK(t.settle() && phase() == no_text && empty());
  t.key('C', ctrl);
  CHECK(t.app.read_from_clipboard() == "safe" && !log.violated && !w.input_state().pointer_captured);
  return 0;
}
