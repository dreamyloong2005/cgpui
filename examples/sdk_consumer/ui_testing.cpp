// Use only the testing driver to resolve two labels with identical names.
#include "cgpui/testing/driver.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <iostream>
#include <memory>

namespace {
using namespace cgpui;

class Jobs final : public View {
 public:
  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder tree(cx);
    ElementId first, second;
    tree.add(tree.root(), {.role = AccessibilityRole::label, .name = "Status",
        .value = "queued", .bounds = {{8, 8}, {100, 24}}}, true, &first);
    tree.add(tree.root(), {.role = AccessibilityRole::label, .name = "Status",
        .value = "ready", .bounds = {{8, 40}, {100, 24}}}, true, &second);
    tree.install(cx);
    FrameObserver::tag(cx, first, "upload");
    FrameObserver::tag(cx, second, "download");
    return {};
  }
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  using namespace cgpui::testing;
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(240, 100), std::make_unique<Jobs>());
  Driver driver(observer, window);
  const Locator status{.name = "Status"};
  const Locator download{.key_path = {"download"}, .name = "Status"};
  if (driver.wait_for_value(status, "ready", 1) != Step::ambiguous) return 1;
  if (driver.wait_for_value(download, "ready", 1) != Step::ok) return 2;
  const auto frames = window.render_snapshot().present_count;
  if (driver.wait_for_value(download, "queued", 2) != Step::timeout ||
      window.render_snapshot().present_count != frames + 2) return 3;
  std::cout << "sdk_ui_testing_consumer: ambiguous name, keyed lookup and wait budget verified\n";
  return 0;
}
