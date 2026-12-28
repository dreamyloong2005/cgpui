#include "scene.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

int main() {
  using namespace cgpui;
  auto app = Application::create();
  if (!app) return 1;
  lab::scene3d::Scene scene;
  const bool smoke = std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME") != nullptr;
  bool complete = false;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("CGPUI   /   Depth intersection").size(960, 650).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_error_callback([](const Error& error) { std::cerr << error.message << '\n'; });
    if (smoke) cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      auto pass = scene.model.pass();
      complete = scene.ready && pass && pass->renders() != 0;
      frame.application.quit();
    });
  };
  const auto result = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return result ? result : (smoke && !complete ? 3 : 0);
}
