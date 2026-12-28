#include "cgpui/testing/driver.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <iostream>
#include <limits>
#include <memory>
#include <variant>

namespace {
using namespace cgpui;
using namespace cgpui::testing;
constexpr Rect port{{40, 30}, {160, 100}};
constexpr Rect inside{{50, 40}, {80, 20}};
constexpr Rect overscan{{50, 160}, {80, 20}}; // In the window, outside the viewport.
constexpr Point wheel{3, -17};
const Locator viewport{.name = "Viewport"};
const Locator target{.name = "Target"};

enum class Mode {
  absent, visible, duplicate_port, disabled_port, disabled_row, duplicate_row,
  below, covered, captured, ignore, veto, reveal, replace,
};

class Scene final : public View {
 public:
  Mode mode = Mode::absent;
  int scrolls = 0;
  bool misrouted = false;
  ElementId sibling;

  AnyElement render(ViewContext& context) override {
    WidgetTreeBuilder tree(context);
    // A global match must neither satisfy nor disambiguate the scoped search.
    tree.add(tree.root(), {.name = "Target", .bounds = {{260, 50}, {90, 20}},
                           .hit_testable = true}, true, &sibling);
    const auto panel = tree.add(tree.root(), {.name = "Viewport", .bounds = port,
                                .hit_testable = true, .enabled = mode != Mode::disabled_port}, true);
    const auto group = tree.add(panel, {.name = "Group", .bounds = port});
    if (mode == Mode::visible || mode == Mode::disabled_row || mode == Mode::duplicate_row)
      tree.add(group, {.name = "Target", .bounds = inside, .hit_testable = true,
                       .enabled = mode != Mode::disabled_row});
    if (mode == Mode::below || mode == Mode::duplicate_row || mode == Mode::reveal)
      tree.add(group, {.name = "Target", .bounds = overscan, .hit_testable = true});
    if (mode == Mode::duplicate_port)
      tree.add(tree.root(), {.name = "Viewport", .bounds = {{220, 100}, {160, 80}}});
    if (mode == Mode::covered)
      tree.add(tree.root(), {.name = "Cover", .bounds = {{110, 70}, {20, 20}},
                             .hit_testable = true, .z_order = 9});
    tree.install(context);
    if (mode == Mode::captured) context.capture_pointer(sibling);
    return {};
  }
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent& event, const ViewContext&) override {
    const auto* scroll = std::get_if<PointerScrolled>(&event);
    if (!scroll) return EventResult::unhandled();
    ++scrolls;
    if (scroll->position.x != 120 || scroll->position.y != 80 ||
        scroll->delta.x != wheel.x || scroll->delta.y != wheel.y) misrouted = true;
    if (mode == Mode::ignore) return EventResult::unhandled();
    if (mode == Mode::veto) return EventResult::cancelled_event();
    if (mode == Mode::reveal) mode = Mode::visible;
    if (mode == Mode::replace) mode = Mode::duplicate_port;
    return EventResult::consumed_event();
  }
};
} // namespace

int main() {
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<Scene>());
  auto& scene = *window.root_view_as<Scene>();
  const Driver driver(observer, window);
  if (driver.scroll_to({.name = "Missing"}, target, wheel, 2) != Step::missing) return 1;
  constexpr auto inf = std::numeric_limits<float>::infinity();
  constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
  for (Point delta : {Point{}, Point{inf, 1}, Point{1, -inf}, Point{nan, 1}, Point{1, nan}})
    if (driver.scroll_to(viewport, target, delta, 2) != Step::not_routable) return 2;
  if (scene.scrolls) return 3;

  struct Case { Mode mode; std::size_t budget; Step expected; int wheels; };
  constexpr Case cases[]{
      {Mode::visible, 3, Step::ok, 0},
      {Mode::below, 0, Step::timeout, 0},
      {Mode::visible, 0, Step::ok, 0},
      {Mode::absent, 0, Step::timeout, 0},
      {Mode::duplicate_port, 3, Step::ambiguous, 0},
      {Mode::disabled_port, 3, Step::disabled, 0},
      {Mode::disabled_row, 3, Step::disabled, 0},
      {Mode::duplicate_row, 3, Step::ambiguous, 0},
      {Mode::covered, 3, Step::occluded, 0},
      {Mode::ignore, 3, Step::unhandled, 1},
      {Mode::veto, 3, Step::cancelled, 1},
      {Mode::absent, 2, Step::timeout, 2},
      {Mode::below, 3, Step::timeout, 3},
      {Mode::reveal, 1, Step::ok, 1}, // Recheck after the last allowed wheel.
      {Mode::replace, 3, Step::ambiguous, 1}, // Never reuse an old route.
      {Mode::captured, 3, Step::occluded, 0},
  };
  for (auto [mode, budget, expected, wheels] : cases) {
    scene.mode = mode;
    const auto before = scene.scrolls;
    const auto frames = window.render_snapshot().present_count;
    const auto step = driver.scroll_to(viewport, target, wheel, budget);
    if (step != expected || scene.scrolls != before + wheels || scene.misrouted ||
        (!budget && window.render_snapshot().present_count != frames + 1)) {
      std::cerr << "mode=" << static_cast<int>(mode) << " budget=" << budget
                << " step=" << static_cast<int>(step) << " wheels=" << scene.scrolls - before << '\n';
      return 4;
    }
  }
  return window.input_state().pointer_capture_owner == PointerCaptureOwner::element(scene.sibling) ? 0 : 5;
}
