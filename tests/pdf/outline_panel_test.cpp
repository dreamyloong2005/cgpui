#include "../../examples/pdf/scene.hpp"
#include "reader_search_fixture.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace search_fixture;

struct Chapters final : Provider {
  using Provider::Provider;
  unsigned outlines = 0;
  PdfResult<std::vector<PdfBookmark>> outline(std::stop_token stop) override {
    Call call(*trace);
    trace->extract(stop);
    if (path == "refresh" && ++outlines == 1) return std::vector<PdfBookmark>(32, {"Old row", 0, 2});
    if (path != "long") return std::vector<PdfBookmark>{{"New document", 0, 1}};
    std::vector<PdfBookmark> items{
        {"Part one", 0, {}}, {"Chapter", 1, 7}, {"海湾", 2, 9}, {"External", 1, {}}};
    for (unsigned i = 0; i < 4091; ++i)
      items.push_back({"Entry " + std::to_string(i), 0, i % pages});
    items.push_back({"Last page", 0, pages - 1});
    return items;
  }
};
} // namespace

int main() {
  using namespace search_fixture;
  constexpr std::string_view tree = "PDF outline", page = "PDF reader", field = "PDF find";
  TestApp app;
  FrameObserver observer(app);
  auto log = std::make_shared<Trace>();
  auto scene = std::make_unique<lab::pdf::Scene>("long", [log] { return std::make_unique<Chapters>(log); });
  auto& reader = scene->reader;
  auto win = app.open_window(WindowOptions{}.size(960, 620), std::move(scene));
  const auto key = [&](unsigned code) {
    win.dispatch_keystroke({.key_code = code});
    win.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(win);
    if (!frame) return NodeSample{};
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it == frame->nodes.end() ? NodeSample{} : *it;
  };
  const auto rows = [&] {
    return std::ranges::count(observer.latest(win)->nodes, AccessibilityRole::tree_item, &NodeSample::role);
  };
  const auto focused = [&](std::string_view name) {
    const auto n = node(name);
    return n.focusable && n.element_id && n.element_id == win.input_state().keyboard_focus_element_owner;
  };
  const auto click = [&](std::string_view name) {
    const auto row = node(name);
    if (row.role != AccessibilityRole::tree_item || !row.bounds) return false;
    const auto [p, size] = *row.bounds;
    const Point at{p.x + size.width / 2, p.y + size.height / 2};
    win.dispatch_pointer_button(MouseButton::left, true, at);
    win.dispatch_pointer_button(MouseButton::left, false, at);
    win.draw_frame();
    return true;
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
    return s.ready && s.error.empty() && !s.images.jobs.active && !s.images.jobs.queued &&
           s.outline.phase != OutlinePhase::loading;
  };
  const auto opened = [&] {
    return ready() && reader.status().outline.phase == OutlinePhase::ready &&
           focused(tree) && node(tree).role == AccessibilityRole::tree && rows() > 0;
  };
  const auto closed = [&] { return focused(page) && !node(tree).bounds && !rows(); };
  const auto held_empty = [&] {
    const bool empty = until([&] { return log->blocked.load(); }) &&
        reader.status().outline.phase == OutlinePhase::loading && !rows() && !node("Old row").bounds;
    log->resume.release();
    return empty;
  };

  win.draw_frame();
  CHECK(until(ready) && closed() && !log->reads);
  log->arm(1);
  key('B');
  CHECK(held_empty());
  CHECK(until(opened) && rows() <= 15 && reader.bookmarks().size() == 4096);
  CHECK(node("海湾").bounds && !node("Last page").bounds);
  key(36); // Home
  key(37); // Collapse part, including grandchildren.
  CHECK(!node("Chapter").bounds && !node("海湾").bounds && node("Entry 0").bounds);
  key(13); // A group without a destination toggles, but does not jump.
  CHECK(node("Chapter").bounds && node("海湾").bounds && !reader.status().page);
  key(39); // Chapter
  key(39); // 海湾
  key(37); // Back to its parent
  key(37); // Collapse just this chapter
  CHECK(node("Chapter").bounds && !node("海湾").bounds && node("External").bounds);
  key(39);
  key(40);
  key(40);
  key(38);
  CHECK(node("海湾").bounds && !reader.status().page);
  key(13);
  CHECK(until(ready) && reader.status().page == 9);
  CHECK(click("External") && reader.status().page == 9 && !app.opened_url());
  CHECK(click("Entry 2") && until(ready) && reader.status().page == 2);
  key(35); // End must reveal the final virtual row, not turn the page.
  CHECK(node("Last page").bounds && !node("Part one").bounds && rows() <= 15 && reader.status().page == 2);
  key(13);
  CHECK(until(ready) && reader.status().page == 20 && log->reads == 1);
  key(36);
  CHECK(node("Part one").bounds && !node("Last page").bounds && reader.status().page == 20);
  key(27);
  CHECK(closed());

  key('B');
  CHECK(until(opened));
  key('B');
  CHECK(closed());
  key('B');
  CHECK(until(opened));
  key(114); // F3 transfers focus to the search field.
  CHECK(focused(field) && !node(tree).bounds);
  key(27);
  CHECK(closed());
  key('B');
  CHECK(until(opened));
  key(35);
  reader.open("refresh");
  win.draw_frame();
  CHECK(until(ready) && closed() && reader.bookmarks().empty() && !reader.status().page);
  key('B');
  CHECK(until(opened) && node("Old row").bounds && !node("Last page").bounds);
  key(35); // Leave focus beyond the last row of the replacement outline.
  CHECK(node("PDF outline status").value.starts_with("32 / 32"));
  const auto generation = reader.status().generation;
  reader.clear_outline();
  log->arm(1);
  CHECK(reader.request_outline());
  win.draw_frame();
  CHECK(held_empty() && until(opened) && reader.status().generation == generation);
  CHECK(rows() == 1 && node("New document").bounds && !node("Old row").bounds);
  CHECK(node("PDF outline status").value.starts_with("1 / 1"));
  key(13);
  CHECK(until(ready) && reader.status().page == 1);
  win.simulate_resize({319, 319}, {1});
  win.draw_frame();
  CHECK(until(ready) && closed() && !log->violated);
  return 0;
}
