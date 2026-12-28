#include "cgpui/devtools/selection.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/widget_tree.hpp"

namespace {
using namespace cgpui;
class Scene final : public View {
 public:
  WindowRuntime* runtime = nullptr;
  int events = 0;

  AnyElement render(ViewContext& cx) override {
    runtime = &cx.runtime;
    WidgetTreeBuilder tree(cx);
    tree.add(tree.root(), WidgetNode{.role = AccessibilityRole::button, .name = "Action",
        .bounds = {{10, 10}, {40, 40}}, .hit_testable = true}, true);
    tree.install(cx);
    return {};
  }
  EventResult handle_event(const PlatformEvent&, const ViewContext&) override {
    ++events;
    return EventResult::unhandled();
  }
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(100, 100), std::make_unique<Scene>());
  auto* scene = window.root_view_as<Scene>();
  window.draw_frame();
  auto frame = observer.latest(window);
  if (!frame || frame->nodes.size() != 2 || !scene->runtime) return 1;
  auto& runtime = *scene->runtime;
  const int events = scene->events;
  const Point point{25, 20};
  const auto live = devtools::pick(*frame, point, observer, runtime);
  if (live.exact != NodeHandle{frame->key, 1} || live.geometry.empty() ||
      scene->events != events || window.input_state().hovered_element_id) return 2;
  window.draw_frame();
  auto current = observer.latest(window);
  if (!current || current->key == frame->key) return 3;
  const auto historical = devtools::pick(*frame, point, observer, runtime);
  if (historical.exact || historical.geometry != live.geometry || scene->events != events) return 4;
  window.simulate_resize({200, 200}, {2});
  if (devtools::pick(*current, point, observer, runtime).exact) return 5;
  window.draw_frame();
  current = observer.latest(window);
  (void)window.dispatch_platform_event(WindowCloseRequested{});
  const auto closed = devtools::pick(*current, point, observer, runtime);
  return !closed.exact && !closed.geometry.empty() ? 0 : 6;
}
