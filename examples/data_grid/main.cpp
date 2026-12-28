#include "scene.hpp"
#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>

int main() {
  using namespace cgpui;
  auto app = Application::create();
  if (!app) return 1;
  auto scene = lab::grid::make_billion();
  AppRunnerOptions options;
  enable_text_clipboard(options);
  options.window = WindowOptions{}.title("CGPUI   /   DataGrid").size(1160, 720).to_descriptor();
  if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
    options.setup_context = [](AppContext& cx) {
      cx.runtime.set_after_frame_callback([](const ViewContext& frame) { frame.application.quit(); });
    };
  const auto result = app->run(*scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return result ? result : (scene->ready ? 0 : 2);
}
