#include "native_progress.hpp"
#include "../ui/runtime_window_lifecycle_test_support.hpp"

namespace {
using namespace runtime_window_test;

int check(bool expose) {
  Application app;
  View root;
  std::vector<std::unique_ptr<Renderer>> renderers;
  cgpui::WindowRuntime runtime(app, root, [&](const auto&) -> cgpui::Result<cgpui::Renderer*> {
    renderers.push_back(std::make_unique<Renderer>(app.last_created));
    return renderers.back().get();
  });
  dock_test::NativeProgress progress;
  bool busy = false;
  int checked = 0, nested = 0, error = 0;
  app.on_run = [&] {
    app.root->inline_redraw = true;
    const auto id = runtime.open_window(cgpui::WindowOptions{}, std::make_unique<View>()).runtime_id;
    const auto child = app.children.back();
    runtime.set_after_frame_callback([&, id](const cgpui::ViewContext& cx) {
      const bool primary = cx.window_runtime_id == runtime.root_window_runtime_id();
      progress.frame(busy, primary);
      if (busy) { ++nested; return; }
      if (primary) { ++checked; return; }
      busy = true;
      if (cx.window_runtime_id != id || !progress.check_close_on_root(runtime)) error = 1;
      busy = false;
    });
    child->emit(cgpui::WindowRedrawRequested{});
    if (nested || checked) error = 2;
    child->emit(cgpui::WindowCloseRequested{});
    if (expose) app.root->emit(cgpui::WindowRedrawRequested{});
    app.wake();
    app.wake();
    if (!error && (checked != 1 || nested || !child->destroyed)) error = 3;
  };
  return runtime.run({}, {.request_initial_redraw = false}) ? 4 : error;
}
} // namespace

int main() {
  if (auto result = check(false)) return result;
  return check(true);
}
