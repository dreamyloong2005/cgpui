#include "session.hpp"

#include "../component_lab/effect_file.hpp"
#include "cgpui/prelude.hpp"

#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
  using namespace cgpui;
  const std::string_view mode = argc == 2 ? argv[1] : "";
  const bool smoke = mode == "--smoke" || mode == "--grid-smoke" || mode == "--flex-smoke";
  inspector::Session session;
  session.grid_mode = mode == "--grid" || mode == "--grid-smoke";
  session.flex_mode = mode == "--flex" || mode == "--flex-smoke";
  session.editing_enabled = argc > 1 && std::string_view(argv[1]) == "--edit";
  for (int i = session.editing_enabled ? 2 : 1; !smoke && !session.layout_mode() && i < argc; i += 2) {
    const std::string_view arg = argv[i];
    const std::string_view value = i + 1 < argc ? argv[i + 1] : "";
    if (!value.empty() && value != "--grid" && value != "--grid-smoke" &&
        value != "--flex" && value != "--flex-smoke") {
      if (arg == "--watch-effect" && argc == 3) {
        session.watch_effect = true;
        session.live_path = argv[i + 1];
        continue;
      }
      if (arg == "--live" && session.live_path.empty()) {
        session.live_path = argv[i + 1];
        continue;
      }
      if (arg == "--effect" && !session.effect) {
        auto program = lab::load_effect(argv[i + 1]);
        if (!program) { std::cerr << program.error().message << '\n'; return 2; }
        session.effect = *program;
        continue;
      }
    }
    std::cerr << "Usage: lab_inspector [--smoke | --grid | --grid-smoke | --flex | --flex-smoke | --watch-effect <feed> | "
                 "[--edit] [--live <file>] [--effect <package>]]\n";
    return 2;
  }
  if (session.editing_enabled && session.live_path.empty()) {
    std::cerr << "Parameter editing requires --edit --live <file>\n";
    return 2;
  }
  auto app = Application::create();
  if (!app) return 3;
  auto scene = session.make_scene(false);
  AppRunnerOptions options;
  options.window = WindowOptions{}.title(session.scene_title(false)).size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& context) { session.attach(context, smoke); };
  const int status = app->run(*scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return status || (smoke && !session.verified) ? 1 : 0;
}
