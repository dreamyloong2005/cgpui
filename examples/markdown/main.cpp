#include "scene.hpp"
#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>

// Keep the narrow main expected by the ASan launcher without passing file
// names through the system ANSI code page.
int main() {
  int argc = 0;
  std::unique_ptr<wchar_t*, decltype(&LocalFree)> args(CommandLineToArgvW(GetCommandLineW(), &argc), &LocalFree);
  if (!args) return 2;
  const auto argv = args.get();
#else
int main(int argc, char** argv) {
#endif
  using namespace cgpui;
  if (argc > 3) {
    std::cerr << "Usage: lab_markdown [INPUT.md [NEW_COPY.md]]\n";
    return 2;
  }
  const auto output = argc > 2 ? std::filesystem::path(argv[2]) : std::filesystem::path{};
  auto scene = argc > 1 ? std::make_unique<lab::markdown::Scene>(argv[1], output)
                        : lab::markdown::make_markdown();
  if (!scene->loaded()) {
    std::cerr << "lab_markdown: " << scene->status() << '\n';
    return 2;
  }
  auto app = Application::create();
  if (!app) return 1;
  AppRunnerOptions options;
  enable_text_clipboard(options);
  options.window = WindowOptions{}.title("CGPUI   /   Markdown").size(1120, 720).to_descriptor();
  if (std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME"))
    options.setup_context = [](AppContext& cx) {
      cx.runtime.set_after_frame_callback([](const ViewContext& frame) { frame.application.quit(); });
    };
  const auto result = app->run(*scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return result ? result : (scene->ready ? 0 : 2);
}
