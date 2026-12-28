#include "ledger_scene.hpp"
#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) try {
  using namespace cgpui;
  const bool create = argc == 3 && std::string_view(argv[1]) == "--create-ledger";
  if (argc != 2 && !create) {
    std::cerr << "usage: lab_grid_ledger [--create-ledger] FILE\n";
    return 2;
  }
  const std::filesystem::path file(argv[argc - 1]);
  if (create && !lab::grid::Ledger::create(file, 4096)) {
    std::cerr << "Cannot create ledger. Choose a new file in a writable directory.\n";
    return 2;
  }
  lab::grid::LedgerScene scene(file);
  auto app = Application::create();
  if (!app) return 1;
  AppRunnerOptions options;
  enable_text_clipboard(options);
  options.window = WindowOptions{}.title("CGPUI   /   Ledger   /   Session edits only")
      .size(1160, 720).to_descriptor();
  if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
    options.setup_context = [&](AppContext& cx) {
      cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
        if (scene.settled()) frame.application.quit();
      });
    };
  const auto result = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return result ? result : (scene.ready && !scene.data.pages.failed() ? 0 : 2);
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 2;
}
