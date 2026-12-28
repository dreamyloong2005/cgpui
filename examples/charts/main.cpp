#include "scene.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>

int main() {
  using namespace cgpui;
  auto app = Application::create();
  if (!app) return 1;
  auto scene = lab::charts::make_charts();
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("CGPUI   /   Signal monitor").size(1160, 660).to_descriptor();
  if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
    options.setup_context = [](AppContext& cx) {
      cx.runtime.set_after_frame_callback([](const ViewContext& frame) { frame.application.quit(); });
    };
  const auto result = app->run(*scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return result ? result : (scene->ready ? 0 : 2);
}
