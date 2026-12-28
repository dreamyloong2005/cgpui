#include "../../examples/dock/workspace.hpp"
#include "manual_snapshot.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;
using namespace lab::dock;
using State = PlatformWindowDisplayState;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

constexpr DockDisplay primary{{{0, 0}, {1200, 800}}, 1};
constexpr Rect detached{{-1200, 100}, {480, 340}};

struct PlacementDesktop final : Desktop {
  std::vector<DockDisplay> outputs{primary, {{{-1440, 0}, {1440, 1080}}, 1.5F}};
  DisplayState state = State::normal;
  bool refuse = false;
  mutable Rect child;
  mutable std::vector<WindowRuntimeId> requests;

  System system(const Record&) const override { return System::win32; }
  std::vector<DockDisplay> displays(const Record&) const override { return outputs; }
  DisplayState display_state(const Record& r) const override {
    return r.descriptor.kind == WindowKind::floating ? state : State::normal;
  }
  std::optional<Frame> frame(const Record& r) const override {
    if (display_state(r) != State::normal) return {};
    const auto rect = r.descriptor.kind == WindowKind::floating ? child : Rect{{20, 30}, {960, 520}};
    return Frame{rect, {16, 40}, {rect.origin, 1}, static_cast<std::uintptr_t>(r.runtime_id.value)};
  }
  std::uintptr_t hit(const Record&, Point) const override { return 0; }
  void prepare(WindowOptions& options, Rect bounds, const Record*) const override {
    child = bounds;
    options.descriptor.position = bounds.origin;
    options.size(bounds.size);
  }
  bool apply(const Record& r, Rect bounds) const override {
    requests.push_back(r.runtime_id);
    if (refuse || display_state(r) != State::normal || r.descriptor.kind != WindowKind::floating)
      return false;
    child = bounds;
    return true;
  }
};

bool unplug(State state) {
  PlacementDesktop desktop;
  Workspace ws(desktop);
  TestApp app;
  auto main = app.open_window(WindowOptions{}.size(960, 520), make_workspace(ws));
  main.draw_frame();
  CHECK(ws.session.detach(3, detached));
  const auto floating = ws.windows.at(2);
  app.window(floating)->draw_frame();
  desktop.state = state;
  desktop.outputs.pop_back();
  CHECK(ws.refresh_displays());
  const auto generation = ws.generation;
  const auto revision = ws.session.revision();
  CHECK(!ws.refresh_displays() && desktop.requests.empty() && desktop.child.origin.x == -1200);

  // An empty enumeration must not consume the pending work using a stale list.
  desktop.state = State::normal;
  desktop.child.size = {530, 350};
  desktop.outputs.clear();
  CHECK(!ws.refresh_displays() && desktop.requests.empty());
  desktop.outputs.push_back(primary);
  // Both the initial capture and a later preview belong to this new drag.
  main.draw_frame();
  const auto tab = *main.root_view_as<Scene>()->host.tab_rect(1);
  main.dispatch_pointer_button(MouseButton::left, true, {tab.origin.x + 18, tab.origin.y + 17});
  CHECK(main.input_state().pointer_captured && !ws.preview);
  CHECK(!ws.refresh_displays() && desktop.requests.empty());
  main.dispatch_pointer_move({-100, 120});
  CHECK(ws.preview && !ws.refresh_displays() && desktop.requests.empty());
  CHECK(ws.preview && main.input_state().pointer_captured);
  main.dispatch_keystroke({.key_code = 27});
  main.dispatch_pointer_button(MouseButton::left, false, {-100, 120});
  CHECK(!ws.preview && !main.input_state().pointer_captured);
  CHECK(!ws.refresh_displays() && desktop.requests.size() == 1);
  CHECK(desktop.requests.front() == floating && desktop.child.origin.x == 0);
  CHECK(desktop.child.size.width == 530 && desktop.child.size.height == 350);
  desktop.child.origin.x = -5; // A new user move must not be undone every tick.
  CHECK(!ws.refresh_displays() && desktop.requests.size() == 1 && desktop.child.origin.x == -5);
  CHECK(ws.generation == generation && ws.session.revision() == revision);
  return true;
}

bool restore_and_retire() {
  PlacementDesktop desktop;
  Workspace ws(desktop);
  TestApp app;
  FrameObserver observer(app);
  const auto snapshot = [&] { return dock_test::manual_snapshot(ws, observer); };
  auto main = app.open_window(WindowOptions{}.size(960, 520), make_workspace(ws));
  main.draw_frame();
  CHECK(ws.session.detach(3, detached));
  const auto original = ws.windows.at(2);
  app.window(original)->draw_frame();
  const auto saved = ws.snapshot();

  desktop.child = {{120, 40}, {330, 220}}; // Already fits, but not the Ctrl+O geometry.
  const auto outputs = desktop.outputs;
  desktop.outputs.clear();
  CHECK(ws.restore(saved) && desktop.requests.empty() && ws.snapshot().windows.at(2).bounds.origin.x == -1200);
  const auto before = ws.generation;
  constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
  for (auto bad : {DockDisplay{{{0, 0}, {0, 800}}}, DockDisplay{{{nan, 0}, {800, 600}}},
                   DockDisplay{primary.work, 0}, DockDisplay{primary.work, 1, nan}}) {
    desktop.outputs = {primary, bad};
    CHECK(!ws.refresh_displays() && desktop.requests.empty() && ws.generation == before);
    CHECK(snapshot().contains(R"("displays":[])"));
    CHECK(ws.pending_placement(2, original) == PlacementTarget::restore);
  }
  desktop.outputs = outputs;
  desktop.state = State::maximized;
  desktop.outputs.front().backing_scale = 2;
  CHECK(ws.refresh_displays() && desktop.requests.empty());
  CHECK(snapshot().contains(R"("display_state":"maximized","placement":"restore")"));
  desktop.state.reset();
  CHECK(!ws.refresh_displays() && desktop.requests.empty());
  CHECK(snapshot().contains(R"("display_state":null,"placement":"restore")"));
  auto invalid = saved;
  invalid.windows.at(2).root = 0;
  CHECK(!ws.replace_panels(invalid)); // Failed model swap must preserve the pending target.
  const auto generation = ws.generation;
  const auto revision = ws.session.revision();
  desktop.state = State::normal;
  CHECK(ws.snapshot().windows.at(2).bounds.size.width == 480);
  CHECK(snapshot().contains(R"("display_state":"normal","placement":"restore")"));
  CHECK(!ws.refresh_displays() && desktop.requests.size() == 1);
  CHECK(!snapshot().contains(R"("placement":"restore")"));
  CHECK(desktop.child.origin.x == -1200 && desktop.child.origin.y == 100);
  CHECK(desktop.child.size.width == 480 && desktop.child.size.height == 340);
  CHECK(ws.generation == generation && ws.session.revision() == revision);

  // A failed placement is terminal until another explicit restore.
  desktop.child.origin.x = 120;
  desktop.state = State::minimized;
  CHECK(ws.restore(saved) && desktop.requests.size() == 1);
  desktop.state = State::normal;
  desktop.refuse = true;
  CHECK(!ws.refresh_displays() && desktop.requests.size() == 2);
  CHECK(ws.status.contains("Ctrl+Shift+Home"));
  desktop.refuse = false;
  CHECK(!ws.refresh_displays() && !ws.refresh_displays());
  CHECK(desktop.requests.size() == 2 && desktop.child.origin.x == 120);

  desktop.state = State::fullscreen;
  CHECK(ws.restore(saved) && ws.session.return_window(2) && !ws.windows.contains(2));
  desktop.state = State::normal;
  CHECK(ws.session.detach(3, {{210, 80}, {400, 310}}));
  const auto replacement = ws.windows.at(2);
  CHECK(replacement != original);
  app.window(replacement)->draw_frame();
  CHECK(!ws.refresh_displays() && desktop.requests.size() == 2);
  CHECK(desktop.child.origin.x == 210 && desktop.child.size.width == 400);

  // A successful model-only switch drops the old profile's geometry,
  // but still fits the live window when its display has disappeared.
  desktop.state = State::minimized;
  CHECK(ws.restore(saved));
  desktop.outputs.pop_back();
  CHECK(ws.refresh_displays() && ws.replace_panels(saved));
  CHECK(snapshot().contains(R"("display_state":"minimized","placement":"fit")"));
  desktop.state = State::normal;
  desktop.child.origin.x = -30;
  CHECK(ws.snapshot().windows.at(2).bounds.origin.x == -30);
  CHECK(!ws.refresh_displays() && desktop.requests.size() == 3);
  CHECK(desktop.child.origin.x == 0 && desktop.child.size.width == 400);

  // A new window may use the saved size, but the last successful poll
  // must not supply its initial position while displays are unavailable.
  CHECK(ws.session.return_window(2));
  desktop.outputs.clear();
  CHECK(ws.restore(saved) && desktop.requests.size() == 3);
  const auto reopened = ws.windows.at(2);
  auto child = *app.window(reopened);
  CHECK(reopened != replacement && !child.descriptor().position);
  CHECK(child.descriptor().size.width == 480 && child.descriptor().size.height == 340);
  desktop.child = {{210, 120}, child.descriptor().size}; // OS-selected initial position.
  child.draw_frame();
  CHECK(!ws.refresh_displays() && desktop.requests.size() == 3);
  desktop.outputs = outputs;
  CHECK(ws.refresh_displays() && desktop.requests.size() == 4 && desktop.requests.back() == reopened);
  CHECK(desktop.child.origin.x == -1200 && desktop.child.size.width == 480);
  CHECK(ws.session.layout().valid());
  return true;
}
} // namespace

int main() {
  for (auto state : {State::minimized, State::maximized, State::fullscreen})
    if (!unplug(state)) return 1;
  return restore_and_retire() ? 0 : 1;
}
