#include "../../examples/pdf/scene.hpp"
#include "../support/search_clipboard_close.hpp"
#include "reader_search_fixture.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace search_fixture;
  using enum SearchPhase;
  constexpr KeyboardModifiers ctrl{.control = true}, cmd{.super = true}, shift{.shift = true};
  constexpr std::string_view page = "PDF reader", field = "PDF find", status = "PDF search status";
  TestApp app;
  FrameObserver observer(app);
  auto log = std::make_shared<Trace>();
  auto scene = std::make_unique<lab::pdf::Scene>("long", [log] { return std::make_unique<Provider>(log); });
  auto& reader = scene->reader;
  auto win = app.open_window(WindowOptions{}.size(960, 620), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(win);
    if (!frame) return NodeSample{};
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it == frame->nodes.end() ? NodeSample{} : *it;
  };
  const auto focused = [&](std::string_view name) {
    const auto n = node(name);
    return n.focusable && n.element_id && n.element_id == win.input_state().keyboard_focus_element_owner;
  };
  const auto until = [&](auto check) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      app.run_until_parked();
      if (check()) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto ready = [&] {
    const auto s = reader.status();
    return s.ready && !s.images.jobs.active && !s.images.jobs.queued && s.search.phase != searching;
  };
  const auto found = [&](unsigned byte) {
    return until(ready) && reader.status().page == 19 && reader.status().search.phase == match &&
           node(status).value == "Page 20  ·  Byte " + std::to_string(byte);
  };
  const auto closed = [&] {
    return !node(field).bounds && !node(status).bounds && focused(page) && reader.status().search.phase == idle;
  };
  win.draw_frame();
  CHECK(until(ready) && closed());
  const auto first = reader.status();
  key(114); // F3 opens an empty panel without starting a search or resizing the raster.
  CHECK(focused(field) && node(field).role == AccessibilityRole::text_input && node(field).value.empty());
  CHECK(node(status).role == AccessibilityRole::label && node(status).value == "Enter to find");
  CHECK(reader.status().images.uploads == first.images.uploads &&
        reader.status().page_bounds.size.height == first.page_bounds.size.height);
  CHECK(win.dispatch_platform_event(TextInput{"a"}));
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  key(13);
  key(114, shift);
  key(27); // Cancel the composition only.
  CHECK(focused(field) && !log->reads && win.dispatch_platform_event(TextInput{"ba"}));
  CHECK(win.dispatch_platform_event(ImeDeleteSurroundingText{.before_length = 1}));
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(node(field).value == "aba");
  key('F', ctrl);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海"}));
  CHECK(node(field).value == "海" && !log->reads);

  log->arm(9);
  key(13);
  CHECK(until([&] { return log->blocked.load(); }));
  const auto progress = node(status).value;
  log->resume.release();
  CHECK(progress == "Searching 8 / 21" && found(0) && focused(field));
  key('F', cmd);
  CHECK(win.dispatch_platform_event(TextInput{"aba"}) && node(field).value == "aba");
  CHECK(node(status).value == "Enter to find" && reader.status().search.phase == idle);
  key(13);
  CHECK(found(3));
  key(114);
  CHECK(found(5));
  key(13, shift);
  CHECK(found(3));
  key(114, shift);
  CHECK(found(5) && focused(field));
  CHECK(win.dispatch_platform_event(KeyboardKey{.key_code = 114, .repeated = true}));
  CHECK(reader.status().search.phase == match && reader.status().search.byte_offset == 5);

  // F3 also works after focus returns to the page. Drag-select the actual
  // input via its semantic bounds, then edit to invalidate the last result.
  reader.set_continuous(true);
  win.draw_frame();
  CHECK(found(5));
  const auto origin = reader.status().page_bounds.origin;
  const Point p{origin.x + 10, origin.y + 10};
  win.dispatch_pointer_button(MouseButton::left, true, p);
  win.dispatch_pointer_button(MouseButton::left, false, p);
  CHECK(focused(page) && reader.status().search.phase == match);
  key(114);
  CHECK(found(3) && focused(page));
  const auto box = node(field).bounds;
  CHECK(box);
  const Point left{box->origin.x + 2, box->origin.y + box->size.height / 2};
  win.dispatch_pointer_button(MouseButton::left, true, {left.x + box->size.width - 4, left.y});
  CHECK(win.input_state().pointer_captured);
  win.dispatch_pointer_move(left);
  win.dispatch_pointer_button(MouseButton::left, false, left);
  CHECK(!win.input_state().pointer_captured && focused(field));
  CHECK(win.dispatch_platform_event(TextInput{"absent"}) && node(field).value == "absent");
  key(13);
  CHECK(until(ready) && node(status).value == "No matches");
  key(27);
  CHECK(closed() && reader.status().page == 19);

  key('F', ctrl);
  CHECK(focused(field) && node(field).value == "absent");
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "old"}));
  reader.open("blank");
  win.draw_frame();
  CHECK(until(ready) && closed());
  key('F', ctrl);
  key('Z', ctrl);
  CHECK(win.dispatch_platform_event(TextInput{.text = "late", .composed = true}));
  CHECK(focused(field) && node(field).value.empty()); // No history leaks across documents.
  CHECK(win.dispatch_platform_event(TextInput{"missing"}));
  key(13);
  CHECK(until(ready) && node(status).value == "No text layer");
  win.simulate_resize({319, 400}, {1});
  win.draw_frame();
  key(114);
  CHECK(closed());
  win.simulate_resize({640, 800}, {2});
  win.draw_frame();
  key('F', ctrl);
  const auto input = node(field).bounds, label = node(status).bounds;
  CHECK(focused(field) && input && label && input->origin.x + input->size.width <= label->origin.x);
  CHECK(label->size.width > 0 && label->origin.x + label->size.width <= win.viewport_size().width);
  key(27);
  CHECK(until(ready) && closed() && !log->violated);
  reader.open("broken");
  win.draw_frame();
  CHECK(until(ready));
  key(114);
  CHECK(win.dispatch_platform_event(TextInput{"missing"}));
  key(13);
  CHECK(until(ready) && reader.status().search.phase == error && reader.status().error.empty());
  CHECK(!node(status).value.empty() && node(status).value == reader.status().search.error);
  CHECK(cgpui_test::close_during_paste(win) && closed());
  key('F', ctrl);
  CHECK(focused(field) && node(field).value == "missing");
  return 0;
}
