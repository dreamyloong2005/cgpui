#include "pipes.hpp"
#include "preview_host.hpp"
#include "../component_lab/progress.hpp"
#include "cgpui/prelude.hpp"

int main(int argc, char** argv) {
  using namespace cgpui;
  const bool restore = argc == 5 && std::string_view(argv[1]) == "--restore";
  const bool rebuild = restore || (argc == 5 && std::string_view(argv[1]) == "--rebuild");
  if (rebuild) { --argc; ++argv; }
  if ((argc != 4 && argc != 5) || std::string_view(argv[1]) != "--pipes" ||
      (argc == 5 && std::string_view(argv[4]) != "--allow-capture")) return 2;
  inspector::Pipes pipes;
  if (!pipes.open(argv[2], argv[3])) return 2;
  auto first = pipes.first_frame();
  if (!first) return pipes.clean_eof() ? 0 : 4;
  std::optional<inspector::PreviewSeed> seed;
  if (restore) {
    seed = inspector::parse_preview_start(*first);
    if (!seed) return 4;
    *first = "CG1 1 10000 0 0 windows";
  }
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  scene.pause_input(restore);
  if (seed) scene.set_percent(seed->a.percent);
  if (seed && seed->a.slider) scene.focus_slider_on_install();
  std::unique_ptr<inspector::PreviewHost> host;
  TimerId timer;
  bool done = false, clean = false;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("CGPUI Preview A").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    auto child = std::make_unique<lab::Progress>();
    child->pause_input(restore);
    child->set_percent(seed ? seed->b.percent : 75);
    if (seed && seed->b.slider) child->focus_slider_on_install();
    const auto b = cx.open_window(WindowOptions{}.title("CGPUI Preview B").size(400, 240),
                                  std::move(child)).runtime_id;
    host = std::make_unique<inspector::PreviewHost>(cx.runtime, cx.runtime.root_window_runtime_id(), b, argc == 5, rebuild);
    if (seed) {
      host->expect_first(*seed);
      cx.runtime.set_after_frame_callback([&](const ViewContext& frame) { host->observe_first(frame.window_runtime_id); });
    }
    host->start(*first);
    first.reset();
    timer = cx.runtime.schedule_repeating_timer(10, [&](const ViewContext& tick) {
      if (done) return;
      if (auto request = pipes.receive()) host->start(*request);
      if (pipes.connected()) {
        auto reply = host->poll();
        if (!reply || pipes.send(std::move(reply->header), std::move(reply->pixels))) return;
      }
      done = true;
      (void)tick.runtime.cancel_timer(timer);
      // Relinquish both endpoints before native swapchain teardown can block.
      clean = pipes.clean_eof();
      pipes.close();
      tick.application.quit();
    });
  };
  const int status = app->run(scene, [](const RenderSurfaceDescriptor& s) { return create_renderer(s); }, options);
  return !status && done && clean ? 0 : 4;
}
