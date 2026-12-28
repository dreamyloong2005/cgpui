#include "host.hpp"
#include "../component_lab/progress.hpp"
#include "cgpui/prelude.hpp"

#include <string_view>

int main(int argc, char** argv) {
  using namespace cgpui;
  const bool enabled = argc == 2 && std::string_view(argv[1]) == "--enable-inspection";
  if (argc != 1 && !enabled) return 2;
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  inspection::Host host;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Progress A").size(400, 240).to_descriptor();
  if (enabled) options.setup_context = [&](AppContext& context) { host.attach(context); };
  return app->run(scene, [](const RenderSurfaceDescriptor& surface) { return create_renderer(surface); }, options);
}
