#include "window.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>
#include <utility>

int lab::run(cgpui::View& view, std::string title, AfterFrame after_frame) {
  using namespace cgpui;
  auto app = Application::create();
  if (!app) {
    std::cerr << app.error().message << '\n';
    return 1;
  }
  bool presented = false;
  const auto* exit_setting = std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME");
  const bool smoke = exit_setting && std::string_view(exit_setting) != "0";
  AppRunnerOptions options;
  options.window = WindowOptions{}.title(std::move(title)).size(Size{400, 240}).to_descriptor();
  if (after_frame || smoke) {
    options.setup_context = [&](AppContext& cx) {
      cx.runtime.set_after_frame_callback([&](const ViewContext& context) {
        if (context.window_runtime_id != context.runtime.root_window_runtime_id()) return;
        presented = true;
        if (after_frame) after_frame(context);
        else context.application.quit();
      });
    };
  }
  const int status = app->run(view, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return status == 0 && smoke && !presented ? 2 : status;
}
