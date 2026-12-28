#include "../../examples/inspector/preview_host.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace {
using namespace cgpui;

struct Root final : View {
  WindowRuntime* runtime = nullptr;
  AnyElement render(ViewContext& cx) override {
    runtime = &cx.runtime;
    return {};
  }
  void paint(PaintList&, Size) override {}
};

bool check(int amount, bool focus, bool later) {
  TestApp app;
  auto root = app.open_window({}, std::make_unique<Root>());
  root.draw_frame();
  auto& runtime = *root.root_view_as<Root>()->runtime;
  auto scene = std::make_unique<lab::Progress>();
  scene->set_percent(amount);
  if (focus) scene->focus_slider_on_install();
  auto a = app.open_window(WindowOptions{}.size(400, 240), std::move(scene));
  auto b = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  inspector::PreviewHost host(runtime, a.runtime_id(), b.runtime_id(), false);
  host.expect_first({{75, true}, {25, false}});
  if (host.restored()) return false;
  b.draw_frame();
  host.observe_first(b.runtime_id());
  if (host.restored()) return false;
  a.draw_frame();
  if (!later) host.observe_first(a.runtime_id());
  auto& progress = *a.root_view_as<lab::Progress>();
  progress.set_percent(75);
  progress.focus_slider_on_install();
  a.draw_frame();
  host.observe_first(a.runtime_id());
  return host.restored() == (amount == 75 && focus && !later);
}
} // namespace

int main() {
  if (!check(75, true, false)) return 1;
  if (!check(25, true, false)) return 2;
  if (!check(75, false, false)) return 3;
  if (!check(75, true, true)) return 4;
  return 0;
}
