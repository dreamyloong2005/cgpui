#include "../../examples/pdf/scene.hpp"
#include "reader_search_fixture.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace search_fixture;
  constexpr std::string_view panel = "PDF thumbnails", page = "PDF reader";
  TestApp app;
  FrameObserver observer(app);
  auto log = std::make_shared<Trace>();
  auto scene = std::make_unique<lab::pdf::Scene>("long", [log] { return std::make_unique<Provider>(log); });
  auto& reader = scene->reader;
  auto win = app.open_window(WindowOptions{}.size(980, 800), std::move(scene));
  const auto idle = [&] {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      app.run_until_parked();
      const auto s = reader.status();
      if (s.ready && !s.images.jobs.active && !s.images.jobs.queued &&
          s.thumbnails.ready == s.thumbnails.count && !s.thumbnails.failures) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(win);
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it == frame->nodes.end() ? NodeSample{} : *it;
  };
  const auto focus = [&](std::string_view name) {
    const auto n = node(name);
    return n.focusable && n.element_id && n.element_id == win.input_state().keyboard_focus_element_owner;
  };
  const auto key = [&](unsigned code) {
    win.dispatch_keystroke({.key_code = code});
    win.draw_frame();
  };
  const auto click = [&](std::string_view name) {
    const auto row = node(name);
    if (!row.bounds || row.role != AccessibilityRole::list_item) return false;
    const auto [p, size] = *row.bounds;
    const Point at{p.x + size.width / 2, p.y + size.height / 2};
    win.dispatch_pointer_button(MouseButton::left, true, at);
    win.dispatch_pointer_button(MouseButton::left, false, at);
    win.draw_frame();
    return !win.input_state().pointer_captured;
  };
  const auto wheel = [&](float delta) {
    const auto box = node(panel).bounds;
    if (!box) return false;
    win.dispatch_pointer_scroll({0, delta}, {box->origin.x + 25, box->origin.y + 10});
    win.draw_frame();
    return true;
  };
  const auto current = [&](unsigned number) {
    return reader.status().page + 1 == number && node("Thumbnail " + std::to_string(number)).value == "Current page";
  };
  const auto closed = [&] { return !node(panel).bounds && !reader.status().thumbnails.count; };

  win.draw_frame();
  CHECK(idle() && focus(page) && closed());
  reader.set_continuous(true);
  CHECK(reader.go_to(9) && reader.zoom_by(1) && reader.scroll_by(100));
  win.draw_frame();
  CHECK(idle());
  const auto before = reader.status();
  const auto unchanged = [&] {
    const auto s = reader.status();
    return s.continuous && s.page == before.page && s.page_offset == before.page_offset &&
           s.zoom == before.zoom && s.page_bounds.origin.y == before.page_bounds.origin.y &&
           s.page_bounds.size.width == before.page_bounds.size.width;
  };
  key('P');
  CHECK(idle() && unchanged() && focus(panel) && current(10) && reader.status().thumbnails.count == 5);
  CHECK(std::ranges::count(observer.latest(win)->nodes, AccessibilityRole::list_item, &NodeSample::role) == 5);
  const auto uploads = reader.status().images.uploads;
  for (int i = 0; i < 8; ++i) win.draw_frame();
  CHECK(uploads == reader.status().images.uploads);
  key('P');
  CHECK(idle() && unchanged() && focus(page) && closed());
  key('P');
  key(35);
  CHECK(idle() && current(21) && !node("Thumbnail 1").bounds);
  key(36);
  CHECK(idle() && current(1) && !node("Thumbnail 21").bounds);
  CHECK(wheel(-100) && idle() && node("Thumbnail 21").bounds && !reader.status().page);
  CHECK(wheel(std::numeric_limits<float>::infinity()) && node("Thumbnail 21").bounds);
  key(36);
  CHECK(current(1)); // Even if Home didn't move the document, reveal the anchor.
  CHECK(wheel(-100) && click("Thumbnail 21") && current(21));
  CHECK(wheel(100) && click("Thumbnail 1") && idle() && current(1));
  key(40);
  CHECK(current(2));
  const auto item = node("Thumbnail 3");
  CHECK(item.element_id && win.dispatch_platform_event(AccessibilityActionRequested{
      .kind = AccessibilityActionKind::invoke, .element_id = item.element_id->value}));
  win.draw_frame();
  CHECK(current(3));
  win.dispatch_pointer_scroll({0, -110}, {70, 180});
  win.draw_frame();
  CHECK(idle() && reader.status().page > 5 && current(reader.status().page + 1));

  key('L');
  CHECK(!node("PDF link status").bounds && focus(panel));
  key('B');
  CHECK(closed() && focus("PDF outline"));
  key('P');
  CHECK(!node("PDF outline").bounds && focus(panel));
  key(114);
  CHECK(closed() && focus("PDF find"));
  key('P');
  CHECK(closed());
  key(27);
  win.simulate_resize({400, 320}, {1});
  win.draw_frame();
  key('P');
  CHECK(idle() && focus(panel) && reader.status().thumbnails.count == 1);
  const auto anchor = reader.status();
  win.dispatch_window_focus(false);
  CHECK(wheel(-100) && reader.status().thumbnails.first == anchor.thumbnails.first);
  win.dispatch_window_focus(true);
  CHECK(wheel(-100) && node("Thumbnail 21").bounds);
  CHECK(reader.status().page == anchor.page && reader.status().page_offset == anchor.page_offset);
  CHECK(click("Thumbnail 21") && current(21));
  key(27);
  CHECK(closed() && focus(page));
  key('P');
  CHECK(wheel(100) && node("Thumbnail 1").bounds);
  reader.open("blank");
  win.draw_frame();
  CHECK(idle() && closed() && focus(page) && !reader.status().page && reader.status().pages == 3);
  key('P');
  CHECK(idle() && current(1));
  win.simulate_resize({319, 320}, {1});
  win.draw_frame();
  key('P');
  CHECK(idle() && closed() && focus(page) && !log->violated);
  return 0;
}
