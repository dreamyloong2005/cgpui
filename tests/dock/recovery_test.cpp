#include "../../examples/dock/workspace.hpp"
#include "drop_desktop.hpp"
#include "native_progress.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace lab::dock;

struct FakeDesktop final : Desktop {
  System protocol = System::win32;
  std::vector<DockDisplay> outputs{{{{0, 0}, {1200, 800}}, 1},
                                   {{{-1440, 0}, {1440, 1080}}, 1.5F}};
  mutable std::map<std::uint64_t, Frame> frames;
  mutable int requests = 0;
  bool refuse = false;

  System system(const Record&) const override { return protocol; }
  std::vector<DockDisplay> displays(const Record&) const override { return outputs; }
  std::optional<Frame> frame(const Record& r) const override {
    if (protocol == System::wayland) return {};
    const auto id = r.runtime_id.value;
    return frames.try_emplace(id, Frame{{r.descriptor.position.value_or(Point{}), r.viewport_size},
        {16, 40}, {r.descriptor.position.value_or(Point{}),
                   r.descriptor.kind == WindowKind::floating ? 1.5F : 1.0F}, id}).first->second;
  }
  std::uintptr_t hit(const Record&, Point p) const override {
    for (const auto& [id, f] : frames)
      if (contains(Rect{{}, f.bounds.size}, f.client.from_desktop(p))) return id;
    return 0;
  }
  void prepare(WindowOptions& options, Rect rect, const Record*) const override {
    if (protocol != System::wayland) options.descriptor.position = rect.origin;
    options.size(rect.size);
  }
  bool apply(const Record& r, Rect b) const override {
    ++requests;
    if (refuse) return false;
    auto& f = frames.at(r.runtime_id.value);
    f.bounds = b;
    f.client = {b.origin, b.origin.x < 0 ? 1.5F : 1.0F};
    return true;
  }
};

int observed_hit() {
  FakeDesktop fake;
  dock_test::DropDesktop desktop(fake);
  WindowRuntimeRecord source{};
  fake.frames[11] = Frame{{{}, {240, 180}}, {}, {{-900, 10}, 1.5F}, 11};
  const auto query = [&](Point point, std::uintptr_t root, std::uintptr_t child) {
    desktop.begin();
    (void)desktop.hit(source, point);
    return desktop.finish(root, child, fake.outputs);
  };
  const auto root = query({-600, 80}, 11, 12);
  CHECK(root.hit == "root" && root.work == "inside");
  CHECK(query({-600, 80}, 12, 11).hit == "floating");
  CHECK(query({-600, 80}, 12, 13).hit == "other");
  const auto miss = query({-1600, 30}, 11, 12);
  CHECK(miss.hit == "none" && miss.work == "outside");
  CHECK(desktop.finish(11, 12, fake.outputs).hit == "not-queried");
  fake.outputs.clear();
  CHECK(query({-600, 80}, 11, 12).work == "unknown");
  desktop.begin();
  CHECK(desktop.hit(source, {-600, 80}) == 11 && desktop.hit(source, {40, 80}) == 0);
  CHECK(desktop.finish(11, 12, fake.outputs).hit == "multiple");
  return 0;
}

int recovery() {
  FakeDesktop desktop;
  Workspace ws(desktop);
  TestApp app;
  auto main = app.open_window(WindowOptions{}.size(960, 520), make_workspace(ws));
  main.draw_frame();
  CHECK(ws.native_drop_available());
  CHECK(ws.session.detach(3, {{-1200, 100}, {480, 340}}));
  const auto floating = ws.windows.at(2);
  auto child = *app.window(floating);
  child.draw_frame();
  const auto saved = ws.snapshot();
  CHECK(saved.windows.at(2).bounds.origin.x == -1200);
  auto& live = desktop.frames.at(floating.value);
  auto& doc = ws.documents.at(3);
  doc.insert_text("!");
  auto* scene = main.root_view_as<Scene>();
  const auto tab = *scene->host.tab_rect(1);
  const Point start{tab.origin.x + 18, tab.origin.y + 17};
  const auto drag = [&] {
    main.dispatch_pointer_button(MouseButton::left, true, start);
    main.dispatch_pointer_move({-840, 400});
  };
  drag();
  CHECK(ws.preview && ws.preview->window == 2 && main.input_state().pointer_captured);
  std::ranges::reverse(desktop.outputs);
  CHECK(!ws.refresh_displays() && ws.preview);
  const auto second = desktop.outputs.front();
  desktop.outputs.erase(desktop.outputs.begin());
  app.advance_time(800);
  main.draw_frame();
  CHECK(!ws.preview && !main.input_state().pointer_captured);
  CHECK(live.bounds.origin.x == 0 && desktop.requests == 1);
  main.dispatch_pointer_button(MouseButton::left, false, {-840, 400});
  CHECK(ws.session.layout().group_of(1) == 1 && ws.session.layout().valid());
  CHECK(!ws.refresh_displays() && desktop.requests == 1);
  desktop.outputs.push_back(second);
  CHECK(ws.refresh_displays() && desktop.requests == 1 && ws.windows.at(2) == floating);
  live.bounds.size = {300, 100};
  CHECK(ws.restore(saved) && ws.windows.at(2) == floating);
  CHECK(live.bounds.origin.x == -1200 && live.bounds.size.width == 480 && desktop.requests == 2);
  CHECK(ws.restore(saved) && desktop.requests == 2);
  desktop.outputs.pop_back();
  CHECK(ws.refresh_displays() && desktop.requests == 3 && live.bounds.origin.x == 0);
  desktop.outputs.push_back(second);
  CHECK(ws.refresh_displays() && ws.restore(saved));
  desktop.outputs.clear();
  CHECK(!ws.refresh_displays() && live.bounds.origin.x == -1200);
  desktop.outputs.push_back({{{0, 0}, {1200, 800}}, 1});
  desktop.refuse = true;
  CHECK(ws.refresh_displays() && ws.status.contains("Ctrl+Shift+Home"));
  main.dispatch_keystroke({.key_code = 36, .modifiers = {.shift = true, .control = true}});
  CHECK(ws.windows.size() == 1 && ws.session.layout().valid() && doc.undo());
  return 0;
}

int transitions() {
  FakeDesktop desktop;
  Workspace ws(desktop);
  TestApp app;
  auto main = app.open_window(WindowOptions{}.size(960, 520), make_workspace(ws));
  main.draw_frame();
  auto* scene = main.root_view_as<Scene>();
  const auto initial = ws.snapshot();
  const auto width = scene->host.panes().front().bounds.size.width;
  main.dispatch_pointer_button(MouseButton::left, true, {width, 150});
  main.dispatch_pointer_move({width + 50, 150});
  const auto ratio = [&] { return std::get<DockSplit>(ws.session.layout().nodes.at(5)).fraction; };
  CHECK(main.input_state().pointer_captured && ratio() > 0.26F);
  CHECK(ws.restore(initial));
  main.draw_frame();
  CHECK(!main.input_state().pointer_captured && ratio() == 0.26F);
  main.dispatch_pointer_button(MouseButton::left, false, {width + 50, 150});
  main.dispatch_pointer_button(MouseButton::left, true, {width, 150});
  main.dispatch_pointer_move({width + 50, 150});
  CHECK(main.input_state().pointer_captured && ratio() > 0.26F);
  main.dispatch_keystroke({.key_code = '0', .modifiers = {.control = true}});
  main.draw_frame();
  main.dispatch_pointer_move({width + 80, 150});
  CHECK(!main.input_state().pointer_captured && ratio() == 0.26F);
  main.dispatch_pointer_button(MouseButton::left, false, {width + 80, 150});

  // A scale-only change between preview and release invalidates the drag,
  // even before the topology timer has fired.
  const auto tab = *scene->host.tab_rect(1);
  main.dispatch_pointer_button(MouseButton::left, true, {tab.origin.x + 18, tab.origin.y + 17});
  main.dispatch_pointer_move({-100, 120});
  CHECK(ws.preview && main.input_state().pointer_captured);
  desktop.outputs.front().backing_scale = 2;
  main.dispatch_pointer_button(MouseButton::left, false, {-100, 120});
  CHECK(!ws.preview && !main.input_state().pointer_captured && ws.windows.size() == 1);
  CHECK(!ws.refresh_displays() && desktop.requests == 0);

  CHECK(ws.session.detach(3, {{-1200, 100}, {480, 340}}));
  auto child = *app.window(ws.windows.at(2));
  child.draw_frame();
  auto saved = ws.snapshot();
  desktop.outputs.pop_back();
  CHECK(ws.restore(saved) && ws.snapshot().windows.at(2).bounds.origin.x == 0);
  return 0;
}

int restricted() {
  FakeDesktop desktop;
  desktop.protocol = System::wayland;
  Workspace ws(desktop);
  TestApp app;
  auto main = app.open_window(WindowOptions{}.size(960, 520), make_workspace(ws));
  main.draw_frame();
  CHECK(!ws.native_drop_available() && !ws.refresh_displays());
  main.dispatch_keystroke({.key_code = 'F', .modifiers = {.control = true}});
  CHECK(ws.windows.size() == 2);
  auto child = *app.window(ws.windows.at(2));
  child.draw_frame();
  CHECK(!child.descriptor().position && desktop.requests == 0);
  child.dispatch_keystroke({.key_code = 'M', .modifiers = {.control = true}});
  CHECK(ws.windows.size() == 1 && ws.session.layout().window_of(ws.session.layout().group_of(3)) == 1);
  return 0;
}

} // namespace

int main() {
  using namespace std::chrono_literals;
  dock_test::NativeProgress watch;
  const auto start = dock_test::NativeProgress::Clock::now();
  watch.advance(2, 0, start);
  watch.frame(true, false);
  watch.advance(2, 0, start + 9s);
  CHECK(!watch.stalled(start + 9999ms) && watch.stalled(start + 10s));
  watch.advance(2, 1, start + 10s);
  CHECK(!watch.stalled(start + 11s));
  watch.advance(3, 1, start + 19s);
  CHECK(!watch.stalled(start + 20s));
  if (auto failure = observed_hit()) return failure;
  if (auto failure = recovery()) return failure;
  if (auto failure = transitions()) return failure;
  return restricted();
}
