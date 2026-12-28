// Opt-in desktop probe. The progress slider receives runtime input, not OS input.
#include "../../examples/component_lab/effect_file.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "../support/native_probe_frames.hpp"
#include "../support/native_probe_loop.hpp"
#include "../support/native_probe_surface.hpp"

#include <array>
#include <cmath>
#include <iostream>

namespace {
using namespace cgpui;
using Pixel = std::array<int, 4>;
constexpr Pixel red{255, 0, 0, 255}, green{0, 255, 0, 255}, blue{0, 0, 255, 255};
constexpr Pixel black{0, 0, 0, 255}, white{255, 255, 255, 255};
constexpr Color fallback{1, 0, 1, 1};

bool pixel(const CaptureTicket& ticket, Point p, Pixel expected) {
  const auto size = ticket.frame()->viewport;
  const auto pixels = ticket.pixels();
  const auto actual = pixels->pixel_rgba8(
      static_cast<unsigned>(p.x * pixels->width / size.width),
      static_cast<unsigned>(p.y * pixels->height / size.height));
  if (!actual) return false;
  for (int i = 0; i < 4; ++i) {
    if (std::abs((*actual)[i] - expected[i]) > 2) {
      std::cerr << "pixel " << p.x << ',' << p.y << " channel " << i
                << " got " << int((*actual)[i]) << " expected " << expected[i] << '\n';
      return false;
    }
  }
  return true;
}

class ProbeView final : public View {
 public:
  explicit ProbeView(EffectHandle handle) : program(handle) { scene.set_effect(handle); }
  AnyElement render(ViewContext& cx) override { return scene.render(cx); }
  EventResult handle_event(const PlatformEvent& e, const ViewContext& cx) override {
    return scene.handle_event(e, cx);
  }
  void paint(PaintList& list, Size size) override {
    scene.paint(list, size);
    list.fill_rect({{0, 0}, {size.width, 30}}, {0, 0, 0, 1});
    ShaderParams params;
    params.v[0][0] = .5f;
    params.v[1] = {1, 0, 0, 1};
    params.v[2] = {0, 0, 1, 1};
    list.push_clip({{20, 0}, {70, 30}});
    list.draw_effect({{0, 0}, {100, 20}}, program, params, fallback);
    list.pop_clip();
    params.v[0][0] = 1;
    list.push_metadata({.opacity = .5f, .transform = {.translate_x = 110}});
    list.draw_effect({{0, 0}, {100, 20}}, program, params, fallback);
    list.pop_metadata();
    params.v[0][0] = .5f;
    list.push_metadata({.transform = {0, 1, -1, 0, 230, 0}});
    list.draw_effect({{0, 0}, {20, 20}}, program, params, fallback);
    list.pop_metadata();
    list.fill_rect({{35, 0}, {10, 20}}, {1, 1, 1, 1});
  }
 private:
  lab::Progress scene;
  EffectHandle program;
};

struct Run {
  using Verdict = native_probe::Result;
  std::unique_ptr<FrameObserver> observer;
  native_probe::Frames frames;
  RendererBackendInfo device;
  std::string_view system;
  CaptureTicket ticket;
  int captures = 0;

  bool verify(const ViewContext& cx, RendererBackend backend) {
    auto frame = ticket.frame();
    const auto* diagnostics = cx.renderer.last_frame_diagnostic_snapshot();
    if (!frame || !ticket.pixels() || frame->backend.backend != backend ||
        frame->key.window != cx.window_runtime_id || !native_probe::same_device(device, frame->backend) ||
        !cx.renderer.effect_support().supported || frame->statistics.effect_command_count != 4 ||
        !diagnostics || diagnostics->submitted_draws.effect_count != 4 ||
        frame->nodes.size() != 3 || !frame->nodes[1].bounds) return false;
    const auto& slider = frame->nodes[2];
    const auto [x, y] = frame->nodes[1].bounds->origin;
    if (!slider.element_id || slider.value != (captures ? "75%" : "25%") ||
        (captures && !slider.focused) ||
        !pixel(ticket, {x + 10, y + 10}, green) ||
        !pixel(ticket, {x + 60, y + 10}, captures ? green : blue) ||
        !pixel(ticket, {10, 10}, black) || !pixel(ticket, {25, 10}, red) ||
        !pixel(ticket, {40, 10}, white) || !pixel(ticket, {65, 10}, blue) ||
        !pixel(ticket, {220, 5}, red) || !pixel(ticket, {220, 15}, blue) ||
        !pixel(ticket, {95, 10}, black) || !pixel(ticket, {130, 10}, {128, 0, 0, 255}))
      return false;
    std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
              << " dpi=" << frame->scale.value << " frame=" << frame->key.present_sequence
              << " slider=" << slider.value << " effects=4 pixels=ok system=" << system
              << " backend=" << native_probe::backend_name(frame->backend.backend) << '\n';
    return true;
  }

  Verdict step(const ViewContext& cx, RendererBackend backend) {
    if (system.empty()) {
      system = native_probe::system_of(cx, cx.window_runtime_id);
      if (system.empty() || (system == "cocoa") != (backend == RendererBackend::metal)) return Verdict::failed;
      device = cx.renderer.backend_info();
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
    }
    while (ticket.status() != CaptureStatus::pending) {
      if (ticket.status() != CaptureStatus::ready || !verify(cx, backend)) return Verdict::failed;
      if (++captures == 2) return Verdict::passed;
      cx.test_context().focus(*ticket.frame()->nodes[2].element_id);
      cx.test_context().dispatch_keystroke(KeyboardKey{.key_code = 39});
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
    }
    return Verdict::pending;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 3) return 2;
  const std::string_view requested = argv[1];
  const auto backend = requested == "dx12" ? RendererBackend::dx12 :
      requested == "metal" ? RendererBackend::metal :
      requested == "vulkan" ? RendererBackend::vulkan : RendererBackend::unknown;
  auto program = lab::load_effect(argv[2]);
  if (!program) { std::cerr << program.error().message << '\n'; return 2; }
  auto app = Application::create();
  if (!app || backend == RendererBackend::unknown) return 3;
  ProbeView view(*program);
  Run run;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("S1 pixel probe").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    run.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (run.frames.finished_now([&] { return run.step(frame, backend); }))
        native_probe::stop_platform_probe(frame.application);
    });
  };
  native_probe::configure_probe_loop(options);
  const int status = app->run(view, [](const RenderSurfaceDescriptor& s) {
    return create_renderer(s);
  }, options);
  return !status && run.frames.passed() ? 0 : 4;
}
