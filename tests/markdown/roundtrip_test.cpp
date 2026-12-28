#include "roundtrip_steps.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

int main() {
  using namespace cgpui;
  markdown_probe::RoundTripFiles files;
  if (!files.prepare()) return 1;
  markdown_probe::RoundTripSteps steps(files);
  TestApp app;
  FrameObserver observer(app);
  using Scene = lab::markdown::Scene;
  auto win = app.open_window(WindowOptions{}.size(1120, 720), std::make_unique<Scene>(files.input, files.output));
  auto& scene = *win.root_view_as<Scene>();
  while (!steps.complete()) {
    win.draw_frame();
    const auto frame = observer.latest(win);
    if (!frame || !steps.advance(scene, *frame, [&](PlatformEvent event) {
      return win.dispatch_platform_event(std::move(event));
    })) return 2;
  }
  const Scene copy(files.output);
  return copy.loaded() && copy.workspace.editor().document().source() == files.original ? 0 : 3;
}
