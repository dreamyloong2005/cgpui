#include "viewer.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>
#include <utility>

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
  if (argc != 2 && argc != 3) {
    std::cerr << "Usage: lab_scene_model FILE.glb | FILE.gltf BUFFER.bin\n";
    return 2;
  }
  using namespace cgpui;
  lab::model::Source source{argv[1], argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{}};
  auto meshes = lab::model::read_model(source.file, source.buffer);
  if (!meshes) { std::cerr << meshes.error().message << '\n'; return 3; }
  lab::model::Viewer viewer(std::move(source));
  if (!viewer.prepare(std::move(*meshes))) { std::cerr << "Cannot frame mesh\n"; return 4; }
  auto app = Application::create();
  if (!app) return 5;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("CGPUI   /   glTF 2.0").size(900, 660).to_descriptor();
  const bool smoke = std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME") != nullptr;
  bool complete = false;
  options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_error_callback([](const cgpui::Error& error) { std::cerr << error.message << '\n'; });
    if (smoke) cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      complete = viewer.ready && viewer.model.pass()->renders() != 0;
      frame.application.quit();
    });
  };
  const auto result = app->run(viewer, [](const auto& surface) { return create_renderer(surface); }, options);
  return result ? result : (smoke && !complete ? 6 : 0);
}
