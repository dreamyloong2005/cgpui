#include "runner.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

namespace lab::maps {

int run(Scene& scene, const char* title) {
  using namespace cgpui;
  auto app = Application::create();
  if (!app) return 1;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title(title).size(1080, 690).to_descriptor();
  const bool once = std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME") != nullptr;
  bool started = false, complete = false;
  if (once) options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!started) {
        started = true;
        (void)frame.schedule_timer(35'000, [](const ViewContext& f) { f.application.quit(); });
      }
      complete = scene.ready && scene.map.visible_ready();
      const auto error = scene.map.visible_error();
      if (!error.empty()) std::cerr << error << '\n';
      if (!scene.ready || complete || !error.empty()) frame.application.quit();
    });
  };
  const auto result = app->run(scene, [](const auto& surface) { return create_renderer(surface); }, options);
  return result ? result : (once && !complete ? 3 : 0);
}

} // namespace lab::maps
