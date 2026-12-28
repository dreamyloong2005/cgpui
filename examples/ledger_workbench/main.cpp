#include "panels.hpp"
#include "../dock/workspace.hpp"

#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) try {
  using namespace cgpui;
  int next = 1;
  const auto flag = [&](std::string_view name) { return next < argc && argv[next] == name; };
  const bool create = flag("--create-ledger");
  if (create) ++next;
  const std::filesystem::path path = next < argc ? argv[next++] : "";
  std::filesystem::path layout;
  if (flag("--layout") && next + 1 < argc) {
    layout = argv[next + 1];
    next += 2;
  }
  if (path.empty() || path.string().starts_with("--") || next != argc || layout == path) {
    std::cerr << "usage: lab_ledger_workbench [--create-ledger] FILE [--layout LAYOUT]\n";
    return 2;
  }
  if (create && !lab::grid::Ledger::create(path, 4096)) {
    std::cerr << "Cannot create ledger. Choose a new file in a writable directory.\n";
    return 2;
  }
  lab::workbench::Panels panels(path);
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  workspace.file = layout;
  auto app = Application::create();
  if (!app) return 3;
  auto scene = lab::dock::make_workspace(workspace);
  AppRunnerOptions options;
  enable_text_clipboard(options);
  WindowOptions window;
  window.title("CGPUI   /   Ledger workbench   /   Session edits only").size(1200, 700);
  workspace.prepare(window);
  options.window = window.to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    workspace.attach(cx);
    if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
      cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
        if (panels.ledger.settled()) frame.application.quit();
      });
  };
  const int result = app->run(*scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return result ? result : (panels.ledger.data.pages.failed() ? 2 : 0);
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 2;
}
