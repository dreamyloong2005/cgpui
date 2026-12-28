// Window replay with an isolated local file. No system clipboard, real IME
// or physical input is required or claimed by this test.
#include "roundtrip_steps.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/window_runtime.hpp"

int main(int argc, char** argv) {
  using namespace cgpui;
  if (argc != 2) return 2;
  const std::string_view name = argv[1];
  RendererBackend backend;
  if (name == "dx12") backend = RendererBackend::dx12;
  else if (name == "vulkan") backend = RendererBackend::vulkan;
  else if (name == "metal") backend = RendererBackend::metal;
  else return 2;
  markdown_probe::RoundTripFiles files;
  if (!files.prepare()) return 3;
  markdown_probe::RoundTripSteps steps(files);
  lab::markdown::Scene scene(files.input, files.output);
  auto app = Application::create();
  if (!app) return 4;
  std::unique_ptr<FrameObserver> observer;
  FrameKey expected{};
  bool passed = false;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Markdown · File round trip").size(1120, 720).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& context) {
      const auto frame = observer->latest(context.window_runtime_id);
      if (!frame || frame->backend.backend != backend || frame->statistics.present_count != 1 ||
          frame->statistics.frame_index != context.frame_index || (steps.count() && frame->key != expected)) {
        context.application.quit();
        return;
      }
      expected = frame->key;
      ++expected.present_sequence;
      const auto ok = steps.advance(scene, *frame, [&](PlatformEvent event) {
        if (const auto* key = std::get_if<KeyboardKey>(&event))
          context.test_context().dispatch_keystroke(*key);
        else if (!scene.handle_event(event, context).consumed) return false;
        context.request_render();
        return true;
      });
      if (ok && !steps.complete()) return;
      if (ok) {
        const lab::markdown::Scene copy(files.output);
        passed = copy.loaded() && copy.workspace.editor().document().source() == files.original;
      }
      if (passed)
        std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                  << " scale=" << frame->scale.value << " backend=" << name << '\n'
                  << "markdown.roundtrip input=injected physical_input=0 present=verified blocks=10000"
                  << " full_parse=matched projections=ok backward=cjk-emoji-rtl fence=ok undo=2 redo=1"
                  << " copy=reopened overwrite=refused frames=" << steps.count() << std::endl;
      context.application.quit();
    });
    const auto timer = cx.runtime.schedule_timer(30'000, [](const ViewContext& frame) {
      std::cerr << "markdown.roundtrip timeout\n";
      frame.application.quit();
    });
    if (!timer.value) app->platform_application().quit();
  };
  const auto rc = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (!rc && passed) return 0;
  std::cerr << "markdown.roundtrip stopped after " << steps.count() << " observations\n";
  return 5;
}
