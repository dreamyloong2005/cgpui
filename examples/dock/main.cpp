#include "workspace.hpp"

#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
  using namespace cgpui;
  lab::dock::Workspace workspace;
  if (argc == 3 && std::string_view(argv[1]) == "--layout") workspace.file = argv[2];
  else if (argc != 1) {
    std::cerr << "Usage: lab_dock [--layout <file>]\n";
    return 2;
  }
  auto app = Application::create();
  if (!app) return 3;
  auto scene = lab::dock::make_workspace(workspace);
  AppRunnerOptions options;
  WindowOptions window;
  window.title("CGPUI   /   Dock workspace").size(1152, 660);
  workspace.prepare(window);
  options.window = window.to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    workspace.attach(cx);
    if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
      cx.runtime.set_after_frame_callback([](const ViewContext& frame) { frame.application.quit(); });
  };
  return app->run(*scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
}
