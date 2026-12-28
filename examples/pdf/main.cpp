#include "fixture.hpp"
#include "outline_fixture.hpp"
#include "scene.hpp"
#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>

int main() {
  int argc = 0;
  std::unique_ptr<wchar_t*, decltype(&LocalFree)> args(CommandLineToArgvW(GetCommandLineW(), &argc), &LocalFree);
  if (!args) return 2;
  const auto argv = args.get();
#else
int main(int argc, char** argv) {
#endif
  using namespace cgpui;
  namespace fs = std::filesystem;
  const bool create = argc >= 2 && fs::path(argv[1]) == "--create-fixture";
  const bool outline = argc >= 2 && fs::path(argv[1]) == "--create-outline";
  if ((create || outline) && argc == 3) {
    if (outline ? lab::pdf::write_outline_fixture(argv[2]) : lab::pdf::write_fixture(argv[2])) return 0;
    std::cerr << "Cannot create fixture. Use a new, writable file path.\n";
    return 2;
  }
  const auto file = argc == 2 ? fs::path(argv[1]) : lab::pdf::environment("CGPUI_PDF_FIXTURE");
  if (create || outline || argc > 2 || file.empty()) {
    std::cerr << "Usage: lab_pdf --create-fixture NEW_FILE  |  --create-outline NEW_FILE  |  lab_pdf [FILE]\n"
                 "Set CGPUI_PDF_FIXTURE when omitting FILE.\n";
    return 2;
  }
  const auto library = lab::pdf::environment("CGPUI_PDFIUM");
  if (!library.is_absolute()) {
    std::cerr << "Set CGPUI_PDFIUM to an absolute path to a trusted PDFium library.\n";
    return 2;
  }
  auto app = Application::create();
  if (!app) return 1;
  lab::pdf::Scene scene(file, library);
  AppRunnerOptions options;
  enable_text_clipboard(options);
  options.window = WindowOptions{}.title("CGPUI   /   PDF reader").size(980, 800).to_descriptor();
  const auto smoke = std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME") != nullptr;
  bool started = false;
  if (smoke) options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      const auto status = scene.reader.status();
      if (status.ready || !status.error.empty()) return frame.application.quit();
      if (!started) {
        started = true;
        (void)frame.schedule_timer(35'000, [](const ViewContext& timeout) { timeout.application.quit(); });
      }
    });
  };
  const auto result = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  const auto status = scene.reader.status();
  if (!status.error.empty()) std::cerr << status.error << '\n';
  if (result) return result;
  return !status.error.empty() || (smoke && !status.ready) ? 3 : 0;
}
