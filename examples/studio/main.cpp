#include "first_frame.hpp"
#include "panels.hpp"
#include "../dock/workspace.hpp"
#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

int main() try {
  using namespace cgpui;
  lab::studio::Panels panels(lab::studio::environment());
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  auto app = Application::create();
  if (!app) return 1;
  auto scene = lab::dock::make_workspace(workspace);
  AppRunnerOptions options;
  enable_text_clipboard(options);
  options.window = WindowOptions{}.size(1200, 690)
      .title("CGPUI Studio    /    Ctrl+3 Data    Ctrl+4 Documents    Ctrl+5 Field    Ctrl+6 Map + PDF"
             "    Ctrl+7 Journal    Ctrl+8 Notes + Signal")
      .to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    workspace.attach(cx);
    cx.runtime.set_error_callback([](const Error& error) { std::cerr << error.message << '\n'; });
    if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
      cx.runtime.set_after_frame_callback([](const ViewContext& frame) {
        lab::studio::report_first_frame();
        frame.application.quit();
      });
  };
  return app->run(*scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 2;
}
