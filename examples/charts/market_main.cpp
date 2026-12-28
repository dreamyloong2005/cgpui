#include "market_scene.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>

int main() {
  using namespace cgpui;
  auto app = Application::create();
  if (!app) return 1;
  lab::charts::MarketScene scene;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("CGPUI   /   Market").size(980, 740).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
      cx.runtime.set_after_frame_callback([](const ViewContext& frame) { frame.application.quit(); });
    else
      (void)cx.runtime.schedule_repeating_timer(500, [&](const ViewContext& frame) {
        if (!scene.playing || !scene.ready || frame.input_state().pointer_captured) return;
        scene.advance();
        frame.request_render();
      });
  };
  const auto result = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return result ? result : (scene.ready ? 0 : 2);
}
